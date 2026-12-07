#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>

class BluetoothClient;
class BluetoothServer;
class NetworkScanner;
class NetworkSwitch;
class UdpServer;

// Phone side of the remote keyboard: turns edits of the input field on the Keyboard page
// into keystrokes and sends them over the current connection (Wi-Fi or Bluetooth).
class RemoteKeyboard : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool ready READ isReady NOTIFY statusChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)

public:
    RemoteKeyboard(NetworkSwitch *networkSwitch, BluetoothServer *btServer, BluetoothClient *btClient,
                   UdpServer *udp, NetworkScanner *scanner, QObject *parent = nullptr);

    // The whole text of the input field, including the word being composed by the
    // keyboard app. The difference from the previous text is typed on the computer.
    Q_INVOKABLE void setText(const QString &text);
    // Continues from this text without typing anything (the field was cleared).
    Q_INVOKABLE void resetText(const QString &text = QString());
    // backspace, delete, enter, tab, escape, left, right, up, down, home, end
    Q_INVOKABLE void pressKey(const QString &name, int count = 1);

    bool isReady() const;
    QString status() const;

signals:
    void statusChanged();

private:
    void queue(const QVariantList &ops);
    void flush();
    void setError(const QString &error);

    NetworkSwitch *m_switch;
    BluetoothServer *m_btServer;
    BluetoothClient *m_btClient;
    UdpServer *m_udp;
    NetworkScanner *m_scanner;

    // Identify messages, so a computer connected twice applies each one once
    const QString m_session;
    qint64 m_seq = 0;

    QString m_text;
    QVariantList m_pending;
    QTimer m_flushTimer;
    QString m_error;
};
