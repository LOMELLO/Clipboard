#ifndef UDPSERVER_H
#define UDPSERVER_H

#include <QObject>
#include <QTcpSocket>
#include <QTcpServer>
#include <QVariantMap>
#include <QVariantList>
#include <QStringList>
#include <QHash>
#include <QTimer>

class UdpServer : public QObject
{
    Q_OBJECT
public:
    explicit UdpServer(QObject *parent = nullptr);
    ~UdpServer();

    static UdpServer& instance();

    void Recive(QStringList data);
    quint16 serverPort() const;

    QVariantList ips;
    // Port the other devices listen on for remote keyboard input
    quint16 peerPort = 1234;

signals:
    void dataReceived(QVariantMap data);
    void serverStopped();

public slots:
    bool startServer(quint16 port);
    void stopServer();
    void updateIps(const QVariantList &newIps);
    void sayHello(QVariantMap item);
    // Remote keyboard: keeps one connection per device open, so keystrokes arrive in order.
    void sendInput(QVariantMap item);
    void closeInputSockets();

private slots:
    void Connection();

protected:
    QTcpServer *m_tcpServer;
    bool isProcessing = false;
    QString lastReceivedHash;
    QStringList Setup();

private:
    void dropInputSocket(QTcpSocket *socket);

    QHash<QString, QTcpSocket *> m_inputSockets;
    QHash<QTcpSocket *, QByteArray> m_inputPending;
    QTimer *m_inputIdle = nullptr;
};

#endif 