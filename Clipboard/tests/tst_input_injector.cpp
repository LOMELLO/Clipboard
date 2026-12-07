#include <QtTest>
#include <QPlainTextEdit>

#include "input/input_injector.h"
#include "input/remote_input.h"

using namespace RemoteInput;

// Types into a real window through the system: run it under X11 (for example Xvfb).
// Not run on Windows, where it would type into whatever window has the focus.
class InputInjectorTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        if (!InputInjector::isSupported()) QSKIP("Needs an X11 display with the XTEST extension");
    }

    void typesTextAndKeys() {
        QPlainTextEdit edit;
        edit.resize(400, 200);
        edit.show();
        edit.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&edit));

        InputInjector injector;
        // Latin and Cyrillic letters, upper case, an emoji (outside any layout), corrections
        QVERIFY(injector.apply({textOp("Hello, Привет 😀 ж"), keyOp("backspace", 2)}));
        QTRY_COMPARE(edit.toPlainText(), QString("Hello, Привет 😀"));

        QVERIFY(injector.apply({textOp("\nnext"), keyOp("left", 4), textOp(">"), keyOp("end"), textOp("!")}));
        QTRY_COMPARE(edit.toPlainText(), QString("Hello, Привет 😀\n>next!"));
    }

    void typesWhatTheDiffProduces() {
        QPlainTextEdit edit;
        edit.show();
        edit.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&edit));

        InputInjector injector;
        QString phone;
        for (const QString &next : {QString("teh"), QString("the "), QString("the cat"), QString("the bat"),
                                    QString("the ba"), QString("Это the ba")}) {
            injector.apply(diff(phone, next));
            phone = next;
            QTRY_COMPARE(edit.toPlainText(), phone);
        }
    }
};

QTEST_MAIN(InputInjectorTest)
#include "tst_input_injector.moc"
