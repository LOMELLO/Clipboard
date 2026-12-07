#include "remote_keyboard.h"

#include "bluetooth.h"
#include "bluetooth_client.h"
#include "bluetooth_transfer.h"
#include "ip.h"
#include "remote_input.h"
#include "server.h"
#include "switch.h"

#include <QUuid>
#include <utility>

RemoteKeyboard::RemoteKeyboard(NetworkSwitch *networkSwitch, BluetoothServer *btServer, BluetoothClient *btClient,
                               UdpServer *udp, NetworkScanner *scanner, QObject *parent)
    : QObject(parent), m_switch(networkSwitch), m_btServer(btServer), m_btClient(btClient),
      m_udp(udp), m_scanner(scanner), m_session(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
    // Keystrokes typed within a few milliseconds travel in one message.
    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(15);
    connect(&m_flushTimer, &QTimer::timeout, this, &RemoteKeyboard::flush);

    if (m_switch) {
        connect(m_switch, &NetworkSwitch::modeChanged, this, [this]() { setError({}); emit statusChanged(); });
        connect(m_switch, &NetworkSwitch::bluetoothStatusChanged, this, &RemoteKeyboard::statusChanged);
    }
    if (m_scanner) connect(m_scanner, &NetworkScanner::devicesUpdated, this, &RemoteKeyboard::statusChanged);
}

void RemoteKeyboard::setText(const QString &text) {
    const QVariantList ops = RemoteInput::diff(m_text, text);
    m_text = text;
    queue(ops);
}

void RemoteKeyboard::resetText(const QString &text) {
    m_text = text;
}

void RemoteKeyboard::pressKey(const QString &name, int count) {
    if (!RemoteInput::isKnownKey(name) || count < 1) return;
    queue({RemoteInput::keyOp(name, qMin(count, RemoteInput::MaxKeyPresses))});
}

bool RemoteKeyboard::isReady() const {
    if (!m_switch) return false;
    if (m_switch->currentMode() == NetworkSwitch::Bluetooth) return m_switch->bluetoothConnected();
    return m_switch->currentMode() == NetworkSwitch::Wifi && m_scanner && !m_scanner->devices().isEmpty();
}

QString RemoteKeyboard::status() const {
    if (!m_error.isEmpty()) return m_error;
    if (!m_switch) return tr("Not connected.");

    if (m_switch->currentMode() == NetworkSwitch::Bluetooth) {
        if (!m_switch->bluetoothConnected())
            return tr("Not connected. Connect a computer over Bluetooth in Settings → Devices.");
        QStringList names;
        if (m_btClient && m_btClient->isConnected()) names.append(m_btClient->peerName());
        if (m_btServer && m_btServer->hasActiveConnections()) names.append(m_btServer->connectedNames());
        names.removeDuplicates();
        return tr("Typing on %1 over Bluetooth").arg(names.join(", "));
    }

    const int devices = m_scanner ? int(m_scanner->devices().size()) : 0;
    if (devices == 0)
        return tr("No devices found in this Wi-Fi network. Open Clipboard on the computer.");
    return tr("Typing on devices in this Wi-Fi network (%n found)", nullptr, devices);
}

void RemoteKeyboard::queue(const QVariantList &ops) {
    if (ops.isEmpty()) return;
    for (const QVariant &op : ops) RemoteInput::append(m_pending, op.toMap());
    if (!m_flushTimer.isActive()) m_flushTimer.start();
}

void RemoteKeyboard::flush() {
    const QVariantList ops = std::exchange(m_pending, {});
    if (ops.isEmpty() || !isReady()) return;

    const QList<QVariantList> messages = RemoteInput::split(ops);
    if (m_switch->currentMode() == NetworkSwitch::Bluetooth) {
        for (const QVariantList &message : messages) {
            // Sent over every connection: the computer drops the copies by their number.
            const QByteArray frame = BluetoothProtocol::encodeInput(message, m_session, ++m_seq);
            bool sent = false;
            if (m_btClient && m_btClient->isConnected()) sent = m_btClient->sendInputFrame(frame) || sent;
            if (m_btServer && m_btServer->hasActiveConnections()) sent = m_btServer->sendInputFrame(frame) || sent;
            if (!sent) {
                setError(tr("Bluetooth is busy with a transfer; some keystrokes were not sent."));
                return;
            }
        }
        setError({});
        return;
    }

    if (!m_udp) return;
    for (const QVariantList &message : messages) {
        // UdpServer works in its own thread; queued calls keep the order of keystrokes.
        const QVariantMap item{{"type", "input"}, {"ops", message}, {"session", m_session}, {"seq", ++m_seq}};
        QMetaObject::invokeMethod(m_udp, "sendInput", Qt::QueuedConnection, Q_ARG(QVariantMap, item));
    }
}

void RemoteKeyboard::setError(const QString &error) {
    if (m_error == error) return;
    m_error = error;
    emit statusChanged();
}
