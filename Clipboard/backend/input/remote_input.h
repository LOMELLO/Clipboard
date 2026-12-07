#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// Keystrokes sent from the phone's remote keyboard to a computer.
// A message is a list of operations, applied in order where the computer's cursor is:
//   {"k": "text", "t": "Hello"}              types the text ('\n' is Enter, '\t' is Tab)
//   {"k": "key",  "n": "backspace", "c": 3}  presses a key c times
namespace RemoteInput {
constexpr int MaxOps = 256;            // operations in one message
constexpr int MaxTextLength = 4096;    // UTF-16 code units of text in one message
constexpr int MaxKeyPresses = 10000;   // key presses in one message

// backspace, delete, enter, tab, escape, left, right, up, down, home, end
bool isKnownKey(const QString &name);
QVariantMap textOp(const QString &text);
QVariantMap keyOp(const QString &name, int count = 1);

// Appends an operation, merging it with the previous one where the result is the same
// (consecutive text, repeated key presses, opposite arrows).
void append(QVariantList &ops, const QVariantMap &op);

// Operations that turn oldText into newText on a computer whose cursor is after oldText.
// The cursor is after newText again afterwards: a change in the middle is reached with
// arrows and the cursor returns to the end. Counts are in user-perceived characters.
QVariantList diff(const QString &oldText, const QString &newText);

// Splits operations into messages that pass validate().
QList<QVariantList> split(const QVariantList &ops);

// Checks a received message: known operations and keys, within the limits above.
bool validate(const QVariantList &ops);

// Every message carries the sender's session (one per app start) and a number that grows
// by one. The same message can arrive twice: phone and computer may be connected over
// Bluetooth in both directions at once, and a computer can be found under two addresses
// in Wi-Fi. accept() lets each message through once.
class Sequence {
public:
    // Messages without a session (seq 0) are always accepted.
    bool accept(const QString &session, qint64 seq);

private:
    QHash<QString, qint64> m_last;
};
}
