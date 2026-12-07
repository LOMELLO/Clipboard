#include <QtTest>
#include <QBuffer>
#include <QDataStream>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTextBoundaryFinder>

#include "bluetooth_transfer.h"
#include "input/remote_input.h"
#include "server.h"

using namespace RemoteInput;

namespace {
// A text field with a cursor that applies operations the way a desktop editor does:
// arrows and Backspace work on user-perceived characters.
struct Editor {
    QString text;
    qsizetype cursor = 0;

    qsizetype step(qsizetype from, bool forward) const {
        QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
        finder.setPosition(from);
        const qsizetype next = forward ? finder.toNextBoundary() : finder.toPreviousBoundary();
        return next < 0 ? from : next;
    }

    void apply(const QVariantList &ops) {
        for (const QVariant &value : ops) {
            const QVariantMap op = value.toMap();
            if (op.value("k") == "text") {
                const QString inserted = op.value("t").toString();
                text.insert(cursor, inserted);
                cursor += inserted.size();
                continue;
            }
            const QString key = op.value("n").toString();
            for (int i = 0; i < op.value("c").toInt(); ++i) {
                if (key == "left") cursor = step(cursor, false);
                else if (key == "right") cursor = step(cursor, true);
                else if (key == "backspace") {
                    const qsizetype start = step(cursor, false);
                    text.remove(start, cursor - start);
                    cursor = start;
                } else QFAIL(qPrintable("unexpected key " + key));
            }
        }
    }
};

QVariantMap ints(QVariantMap op) {
    if (op.contains("c")) op["c"] = op.value("c").toInt();
    return op;
}
}

// Gives the test access to the listening socket of the receiving side.
class Receiver : public UdpServer {
public:
    int openConnections() const {
        return m_tcpServer ? int(m_tcpServer->findChildren<QTcpSocket *>().size()) : 0;
    }
};

class RemoteInputTest : public QObject {
    Q_OBJECT

private slots:
    void diff_data() {
        QTest::addColumn<QString>("before");
        QTest::addColumn<QString>("after");
        QTest::addColumn<QVariantList>("expected");
        const auto row = [](const char *name, const QString &before, const QString &after, const QVariantList &ops) {
            QTest::newRow(name) << before << after << ops;
        };
        row("unchanged", "abc", "abc", {});
        row("first letter", "", "a", {textOp("a")});
        row("typing", "hel", "hello", {textOp("lo")});
        row("cyrillic", "привет", "привет мир", {textOp(" мир")});
        row("backspace", "hello", "hell", {keyOp("backspace")});
        row("clear", "abc", "", {keyOp("backspace", 3)});
        row("autocorrect", "teh", "the ", {keyOp("backspace", 2), textOp("he ")});
        row("middle", "ac", "abc", {keyOp("left"), textOp("b"), keyOp("right")});
        row("before newline", "a\nc", "ab\nc", {keyOp("left", 2), textOp("b"), keyOp("right", 2)});
        row("emoji removed", "hi😀", "hi", {keyOp("backspace")});
        // Both emoji start with the same surrogate: the pair must not be split.
        row("emoji replaced", "a😀", "a😃", {keyOp("backspace"), textOp("😃")});
        row("combining accent", "e", "e\u0301", {keyOp("backspace"), textOp("e\u0301")});
    }

    void diff() {
        QFETCH(QString, before);
        QFETCH(QString, after);
        QFETCH(QVariantList, expected);
        QCOMPARE(RemoteInput::diff(before, after), expected);
    }

    // Whatever the edit, typing the operations after the old text gives the new text,
    // with the cursor at its end again.
    void diffReproducesEveryEdit() {
        const QStringList samples{"", "a", "ab", "abc", "hello world", "hello, world", "Привет", "При вет",
                                  "line\nline", "line\n\nline", QString("😀"), QString("a😀b"), QString("a😃b"),
                                  QString("👍🏽"), QString("👍"), QString("e\u0301"), "aaaa", "aa"};
        for (const QString &before : samples) {
            for (const QString &after : samples) {
                Editor editor{before, before.size()};
                const QVariantList ops = RemoteInput::diff(before, after);
                QVERIFY(ops.isEmpty() || validate(ops));
                editor.apply(ops);
                QVERIFY2(editor.text == after && editor.cursor == after.size(),
                         qPrintable(QString("'%1' -> '%2' gave '%3' at %4").arg(before, after, editor.text)
                                        .arg(editor.cursor)));
            }
        }
    }

    // The field's text after each change, recorded with Gboard on Android: typing, a space,
    // accepting a suggestion ("helo" -> "Helo "), then a suggestion for an earlier word.
    void gboardSessionTypesTheSameText() {
        const QStringList states{"", "T", "Te", "Teh", "Teh ", "Teh h", "Teh he", "Teh hel", "Teh helo",
                                 "Teh Helo ", "The Helo "};
        Editor computer;
        for (qsizetype i = 1; i < states.size(); ++i) {
            const QVariantList ops = RemoteInput::diff(states.at(i - 1), states.at(i));
            QVERIFY(validate(ops));
            computer.apply(ops);
            QCOMPARE(computer.text, states.at(i));
            QCOMPARE(computer.cursor, states.at(i).size());
        }
        QCOMPARE(RemoteInput::diff("Teh helo", "Teh Helo "), (QVariantList{keyOp("backspace", 4), textOp("Helo ")}));
        QCOMPARE(RemoteInput::diff("Teh Helo ", "The Helo "),
                 (QVariantList{keyOp("left", 6), keyOp("backspace", 2), textOp("he"), keyOp("right", 6)}));
    }

    void appendMerges() {
        QVariantList ops;
        append(ops, textOp("ab"));
        append(ops, textOp("c"));
        QCOMPARE(ops, (QVariantList{textOp("abc")}));

        append(ops, keyOp("backspace"));
        append(ops, keyOp("backspace", 2));
        QCOMPARE(ops, (QVariantList{textOp("abc"), keyOp("backspace", 3)}));

        // Opposite arrows cancel out
        ops.clear();
        append(ops, keyOp("right", 5));
        append(ops, keyOp("left", 3));
        QCOMPARE(ops, (QVariantList{keyOp("right", 2)}));
        append(ops, keyOp("left", 5));
        QCOMPARE(ops, (QVariantList{keyOp("left", 3)}));
        append(ops, keyOp("right", 3));
        QCOMPARE(ops, QVariantList{});
    }

    void splitRespectsLimits() {
        QString longText;
        for (int i = 0; i < 3000; ++i) longText += QString("ж😀");
        const QVariantList ops{textOp("start"), textOp(longText), keyOp("backspace", 25000), keyOp("enter")};

        const QList<QVariantList> messages = split(ops);
        QVERIFY(messages.size() > 1);
        QString text;
        int backspaces = 0;
        int enters = 0;
        for (const QVariantList &message : messages) {
            QVERIFY(validate(message));
            for (const QVariant &value : message) {
                const QVariantMap op = value.toMap();
                if (op.value("k") == "text") {
                    QVERIFY(!op.value("t").toString().back().isHighSurrogate());
                    text += op.value("t").toString();
                } else if (op.value("n") == "backspace") backspaces += op.value("c").toInt();
                else enters += op.value("c").toInt();
            }
        }
        QCOMPARE(text, "start" + longText);
        QCOMPARE(backspaces, 25000);
        QCOMPARE(enters, 1);

        QVariantList many;
        for (int i = 0; i < 600; ++i) many.append(i % 2 ? textOp("x") : keyOp("left"));
        for (const QVariantList &message : split(many)) QVERIFY(message.size() <= MaxOps);
    }

    void validateRejectsMalformed_data() {
        QTest::addColumn<QVariantList>("ops");
        QTest::newRow("empty") << QVariantList{};
        QTest::newRow("not a map") << QVariantList{QString("text")};
        QTest::newRow("unknown kind") << QVariantList{QVariantMap{{"k", "mouse"}}};
        QTest::newRow("unknown key") << QVariantList{keyOp("f13")};
        QTest::newRow("zero presses") << QVariantList{keyOp("left", 0)};
        QTest::newRow("fractional presses") << QVariantList{QVariantMap{{"k", "key"}, {"n", "left"}, {"c", 1.5}}};
        QTest::newRow("too many presses") << QVariantList{keyOp("left", MaxKeyPresses), keyOp("right")};
        QTest::newRow("empty text") << QVariantList{textOp("")};
        QTest::newRow("text is a number") << QVariantList{QVariantMap{{"k", "text"}, {"t", 5}}};
        QTest::newRow("text too long") << QVariantList{textOp(QString(MaxTextLength + 1, u'a'))};
        QVariantList tooMany;
        for (int i = 0; i <= MaxOps; ++i) tooMany.append(keyOp("left"));
        QTest::newRow("too many operations") << tooMany;
    }

    void validateRejectsMalformed() {
        QFETCH(QVariantList, ops);
        QVERIFY(!validate(ops));
    }

    void bluetoothRoundTrip() {
        const QVariantList ops{textOp("Привет 😀\n"), keyOp("backspace", 2), keyOp("enter")};
        const QByteArray frame = BluetoothProtocol::encodeInput(ops);
        QVERIFY(frame.startsWith("A:"));
        QVERIFY(frame.endsWith('\n'));
        QCOMPARE(frame.count('\n'), 1);

        QVariantMap item;
        QString error;
        QVERIFY(BluetoothProtocol::decodeLine(frame.chopped(1), &item, &error));
        QCOMPARE(item.value("type").toString(), QString("input"));
        QVariantList decoded;
        for (const QVariant &op : item.value("ops").toList()) decoded.append(ints(op.toMap()));
        QCOMPARE(decoded, ops);

        QVERIFY(BluetoothProtocol::encodeInput({keyOp("f13")}).isEmpty());
        QVERIFY(!BluetoothProtocol::decodeLine(R"(A:{"v":2,"input":[{"k":"key","n":"f13","c":1}]})", &item, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!BluetoothProtocol::decodeLine(R"(A:{"v":2,"input":"text"})", &item, &error));
    }

    // A phone connected twice (Bluetooth in both directions, or two addresses in Wi-Fi)
    // delivers every message twice; each must be typed once.
    void sequenceDropsCopies() {
        Sequence sequence;
        QVERIFY(sequence.accept("phone", 1));
        QVERIFY(!sequence.accept("phone", 1));
        QVERIFY(sequence.accept("phone", 2));
        QVERIFY(sequence.accept("phone", 3));
        QVERIFY(!sequence.accept("phone", 2));
        QVERIFY(!sequence.accept("phone", 3));
        // A restarted app is a new session and starts from 1 again
        QVERIFY(sequence.accept("phone after restart", 1));
        QVERIFY(sequence.accept("phone", 4));
        // Messages of older versions carry no session
        QVERIFY(sequence.accept(QString(), 0));
        QVERIFY(sequence.accept(QString(), 0));
    }

    void bluetoothCarriesSequence() {
        const QByteArray frame = BluetoothProtocol::encodeInput({textOp("a")}, "session-1", 7);
        QVariantMap item;
        QString error;
        QVERIFY(BluetoothProtocol::decodeLine(frame.chopped(1), &item, &error));
        QCOMPARE(item.value("session").toString(), QString("session-1"));
        QCOMPARE(item.value("seq").toLongLong(), 7);

        // Two connections deliver the same frame: the receiver types it once
        Sequence sequence;
        int typed = 0;
        for (int connection = 0; connection < 2; ++connection) {
            QVERIFY(BluetoothProtocol::decodeLine(frame.chopped(1), &item, &error));
            if (sequence.accept(item.value("session").toString(), item.value("seq").toLongLong())) ++typed;
        }
        QCOMPARE(typed, 1);

        const QByteArray input = R"("input":[{"k":"text","t":"a"}])";
        QVERIFY(!BluetoothProtocol::decodeLine("A:{\"v\":2,\"s\":\"x\",\"q\":0," + input + "}", &item, &error));
        QVERIFY(!BluetoothProtocol::decodeLine("A:{\"v\":2,\"s\":\"x\",\"q\":1.5," + input + "}", &item, &error));
        QVERIFY(!BluetoothProtocol::decodeLine("A:{\"v\":2,\"s\":\"" + QByteArray(65, 'x') + "\",\"q\":1," + input + "}",
                                               &item, &error));
    }

    void bluetoothInputFramesAreQuiet() {
        QBuffer device;
        device.open(QIODevice::ReadWrite);
        BluetoothTransfer transfer(&device);
        QSignalSpy finished(&transfer, &BluetoothTransfer::finished);
        QVERIFY(transfer.sendFrame(BluetoothProtocol::encodeInput({textOp("a")}), true));
        QCoreApplication::processEvents();
        QCOMPARE(finished.count(), 0);
        QVERIFY(transfer.sendFrame(BluetoothProtocol::encodeText("clipboard")));
        QTRY_COMPARE(finished.count(), 1);
    }

    void wifiKeepsOneConnectionInOrder() {
        Receiver receiver;
        QVERIFY(receiver.startServer(0));
        QSignalSpy received(&receiver, &UdpServer::dataReceived);

        UdpServer sender;
        sender.ips = {QVariantMap{{"ip", "127.0.0.1"}}};
        sender.peerPort = receiver.serverPort();
        // The first two are sent while the connection is being established.
        for (const QString &text : {QString("first"), QString("second"), QString("third")}) {
            sender.sendInput({{"type", "input"}, {"ops", QVariantList{textOp(text)}}});
            if (text == "second") QTRY_COMPARE(received.count(), 2);
        }
        QTRY_COMPARE(received.count(), 3);
        QStringList texts;
        for (const QList<QVariant> &arguments : received)
            texts.append(arguments.first().toMap().value("ops").toList().first().toMap().value("t").toString());
        QCOMPARE(texts, (QStringList{"first", "second", "third"}));
        QCOMPARE(receiver.openConnections(), 1);

        sender.closeInputSockets();
        QTRY_COMPARE(receiver.openConnections(), 0);
    }

    void wifiClipboardItemStillClosesConnection() {
        Receiver receiver;
        QVERIFY(receiver.startServer(0));
        QSignalSpy received(&receiver, &UdpServer::dataReceived);

        QTcpSocket socket;
        socket.connectToHost(QHostAddress::LocalHost, receiver.serverPort());
        QVERIFY(socket.waitForConnected(5000));
        QByteArray block;
        QDataStream stream(&block, QIODevice::WriteOnly);
        stream.setVersion(QDataStream::Qt_6_0);
        stream << QVariantMap{{"type", "text"}, {"data", "copied"}};
        socket.write(block);

        QTRY_COMPARE(received.count(), 1);
        QCOMPARE(received.first().first().toMap().value("data").toString(), QString("copied"));
        QTRY_COMPARE(socket.state(), QAbstractSocket::UnconnectedState);
    }
};

QTEST_GUILESS_MAIN(RemoteInputTest)
#include "tst_remote_input.moc"
