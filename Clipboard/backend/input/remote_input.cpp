#include "remote_input.h"

#include <QTextBoundaryFinder>
#include <cmath>

namespace {
const QString kText = QStringLiteral("text");
const QString kKey = QStringLiteral("key");

// Grapheme boundaries: an emoji or a letter with an accent is one character for the user.
class Boundaries {
public:
    explicit Boundaries(const QString &text) : m_finder(QTextBoundaryFinder::Grapheme, text), m_size(text.size()) {}
    bool at(qsizetype position) {
        if (position <= 0 || position >= m_size) return true;
        m_finder.setPosition(position);
        return m_finder.isAtBoundary();
    }
private:
    QTextBoundaryFinder m_finder;
    qsizetype m_size;
};

int characters(const QString &text) {
    if (text.isEmpty()) return 0;
    QTextBoundaryFinder finder(QTextBoundaryFinder::Grapheme, text);
    int count = 0;
    while (finder.toNextBoundary() != -1) ++count;
    return count;
}

QString opposite(const QString &key) {
    if (key == QLatin1String("left")) return QStringLiteral("right");
    if (key == QLatin1String("right")) return QStringLiteral("left");
    return {};
}
}

bool RemoteInput::isKnownKey(const QString &name) {
    static const QStringList keys{"backspace", "delete", "enter", "tab", "escape",
                                  "left", "right", "up", "down", "home", "end"};
    return keys.contains(name);
}

QVariantMap RemoteInput::textOp(const QString &text) {
    return {{"k", kText}, {"t", text}};
}

QVariantMap RemoteInput::keyOp(const QString &name, int count) {
    return {{"k", kKey}, {"n", name}, {"c", count}};
}

void RemoteInput::append(QVariantList &ops, const QVariantMap &op) {
    if (!ops.isEmpty()) {
        QVariantMap last = ops.last().toMap();
        const QString kind = op.value("k").toString();
        if (kind == kText && last.value("k").toString() == kText) {
            last["t"] = last.value("t").toString() + op.value("t").toString();
            ops.last() = last;
            return;
        }
        if (kind == kKey && last.value("k").toString() == kKey) {
            const QString name = op.value("n").toString();
            const QString lastName = last.value("n").toString();
            const int count = op.value("c").toInt();
            const int lastCount = last.value("c").toInt();
            if (name == lastName) {
                last["c"] = lastCount + count;
                ops.last() = last;
                return;
            }
            // "right 5" then "left 5" happens when editing in the middle twice in a row.
            if (name == opposite(lastName)) {
                if (lastCount > count) ops.last() = keyOp(lastName, lastCount - count);
                else if (lastCount < count) ops.last() = keyOp(name, count - lastCount);
                else ops.removeLast();
                return;
            }
        }
    }
    ops.append(op);
}

QVariantList RemoteInput::diff(const QString &oldText, const QString &newText) {
    Boundaries oldBounds(oldText);
    Boundaries newBounds(newText);
    const qsizetype shorter = qMin(oldText.size(), newText.size());

    qsizetype prefix = 0;
    while (prefix < shorter && oldText.at(prefix) == newText.at(prefix)) ++prefix;
    while (prefix > 0 && !(oldBounds.at(prefix) && newBounds.at(prefix))) --prefix;

    qsizetype suffix = 0;
    while (suffix < shorter - prefix
           && oldText.at(oldText.size() - 1 - suffix) == newText.at(newText.size() - 1 - suffix)) ++suffix;
    while (suffix > 0 && !(oldBounds.at(oldText.size() - suffix) && newBounds.at(newText.size() - suffix))) --suffix;

    const QString removed = oldText.mid(prefix, oldText.size() - prefix - suffix);
    const QString inserted = newText.mid(prefix, newText.size() - prefix - suffix);
    if (removed.isEmpty() && inserted.isEmpty()) return {};

    QVariantList ops;
    const int tail = characters(oldText.right(suffix));
    if (tail > 0) append(ops, keyOp(QStringLiteral("left"), tail));
    if (!removed.isEmpty()) append(ops, keyOp(QStringLiteral("backspace"), characters(removed)));
    if (!inserted.isEmpty()) append(ops, textOp(inserted));
    if (tail > 0) append(ops, keyOp(QStringLiteral("right"), tail));
    return ops;
}

QList<QVariantList> RemoteInput::split(const QVariantList &ops) {
    QList<QVariantList> messages;
    QVariantList current;
    qsizetype text = 0;
    int keys = 0;
    const auto finish = [&]() {
        if (!current.isEmpty()) messages.append(current);
        current.clear();
        text = 0;
        keys = 0;
    };

    for (const QVariant &value : ops) {
        const QVariantMap op = value.toMap();
        if (op.value("k").toString() == kText) {
            QString rest = op.value("t").toString();
            while (!rest.isEmpty()) {
                if (current.size() >= MaxOps || text >= MaxTextLength) finish();
                qsizetype take = qMin<qsizetype>(rest.size(), MaxTextLength - text);
                // Never split a surrogate pair between two messages.
                if (take < rest.size() && rest.at(take - 1).isHighSurrogate()) --take;
                if (take == 0) {
                    finish();
                    continue;
                }
                current.append(textOp(rest.left(take)));
                text += take;
                rest.remove(0, take);
            }
        } else {
            const QString name = op.value("n").toString();
            int count = op.value("c").toInt();
            while (count > 0) {
                if (current.size() >= MaxOps || keys >= MaxKeyPresses) finish();
                const int take = qMin(count, MaxKeyPresses - keys);
                current.append(keyOp(name, take));
                keys += take;
                count -= take;
            }
        }
    }
    finish();
    return messages;
}

bool RemoteInput::Sequence::accept(const QString &session, qint64 seq) {
    if (session.isEmpty() || seq <= 0) return true;
    const auto last = m_last.constFind(session);
    if (last != m_last.constEnd() && seq <= last.value()) return false;
    // Each start of the phone app is a new session; keep only a few.
    if (last == m_last.constEnd() && m_last.size() >= 16) m_last.clear();
    m_last.insert(session, seq);
    return true;
}

bool RemoteInput::validate(const QVariantList &ops) {
    if (ops.isEmpty() || ops.size() > MaxOps) return false;
    qsizetype text = 0;
    qint64 keys = 0;
    for (const QVariant &value : ops) {
        if (value.typeId() != QMetaType::QVariantMap) return false;
        const QVariantMap op = value.toMap();
        const QString kind = op.value("k").toString();
        if (kind == kText) {
            const QVariant textValue = op.value("t");
            if (textValue.typeId() != QMetaType::QString || textValue.toString().isEmpty()) return false;
            text += textValue.toString().size();
            if (text > MaxTextLength) return false;
        } else if (kind == kKey) {
            if (!isKnownKey(op.value("n").toString())) return false;
            bool ok = false;
            const double count = op.value("c").toDouble(&ok);
            if (!ok || count < 1 || count > MaxKeyPresses || count != std::floor(count)) return false;
            keys += qint64(count);
            if (keys > MaxKeyPresses) return false;
        } else {
            return false;
        }
    }
    return true;
}
