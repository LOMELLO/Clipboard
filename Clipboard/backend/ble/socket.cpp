#include "server.h"
#include <QThread>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QDebug>

UdpServer& UdpServer::instance() {
    static UdpServer *_instance = nullptr;
    if (!_instance) {
        _instance = new UdpServer();
        
        QThread *netThread = new QThread();
        _instance->moveToThread(netThread); 
        
        connect(netThread, &QThread::finished, _instance, &QObject::deleteLater);
        connect(netThread, &QThread::finished, netThread, &QObject::deleteLater);
        
        netThread->start(); 
    }
    return *_instance;
}

UdpServer::UdpServer(QObject *parent) : QObject(parent), m_tcpServer(nullptr) {}

UdpServer::~UdpServer() {
    if (m_tcpServer) {
        m_tcpServer->close();
    }
}

bool UdpServer::startServer(quint16 port) {
    if (!m_tcpServer) {
        m_tcpServer = new QTcpServer();
        connect(m_tcpServer, &QTcpServer::newConnection, this, &UdpServer::Connection);
    }
    
    if (!m_tcpServer->listen(QHostAddress::Any, port)) {
        qDebug() << "error:" << m_tcpServer->errorString();
        return false;
    }
    return true;
}

void UdpServer::stopServer() {
    if (m_tcpServer && m_tcpServer->isListening()) {
        m_tcpServer->close();
    }
    closeInputSockets();
    emit serverStopped();
}

quint16 UdpServer::serverPort() const {
    return m_tcpServer ? m_tcpServer->serverPort() : 0;
}

void UdpServer::updateIps(const QVariantList &newIps) {
    ips = newIps;
}

void UdpServer::Connection() {
    while (m_tcpServer->hasPendingConnections()) {
        QTcpSocket *socket = m_tcpServer->nextPendingConnection();
        QDataStream *stream = new QDataStream(socket);
        stream->setVersion(QDataStream::Qt_6_0);

        qDebug() << "TEST CON";

        connect(socket, &QTcpSocket::readyRead, this, [this, socket, stream]() {
            for (;;) {
                stream->startTransaction();
                QVariantMap receivedMap;
                *stream >> receivedMap;

                if (!stream->commitTransaction()) {
                    // Wait for the rest of an item; data that cannot be read ends the connection.
                    if (stream->status() != QDataStream::ReadPastEnd) socket->disconnectFromHost();
                    return;
                }

                // A remote keyboard session sends many small items over one connection.
                const bool inputSession = receivedMap.value("type").toString() == QLatin1String("input");
                emit dataReceived(receivedMap);

                if (!inputSession) {
                    socket->disconnectFromHost();
                    return;
                }
                auto *idle = socket->findChild<QTimer *>(QStringLiteral("inputIdle"), Qt::FindDirectChildrenOnly);
                if (!idle) {
                    idle = new QTimer(socket);
                    idle->setObjectName(QStringLiteral("inputIdle"));
                    idle->setSingleShot(true);
                    idle->setInterval(2 * 60 * 1000);
                    connect(idle, &QTimer::timeout, socket, &QTcpSocket::disconnectFromHost);
                }
                idle->start();
            }
        });

        connect(socket, &QTcpSocket::disconnected, socket, [socket, stream]() {
            delete stream;
            socket->deleteLater();
        });
    }
}

void UdpServer::sayHello(QVariantMap item) {
    qDebug() << "SEND";
    
    QVariantList localIps = this->ips; 
    
    qDebug() << "IPADRESES" << localIps << item;
    
    if (localIps.isEmpty()) return;

    for (const QVariant &ipadresse : ips) {
        QTcpSocket *socket = new QTcpSocket();
            
        QVariantMap deviceDict = ipadresse.toMap();
        QString ipa = deviceDict["ip"].toString();

        socket->connectToHost(ipa, 1234);

        connect(socket, &QTcpSocket::connected, socket, [socket, item]() {
            QByteArray block;
            QDataStream stream(&block, QIODevice::WriteOnly);
            stream.setVersion(QDataStream::Qt_6_0);

            QVariantMap sendItem = item;
            const QString type = sendItem["type"].toString();
            const QString filePath = sendItem["data"].toString();

            if (type == "files") {
                QVariantList files;
                for (const QString &path : sendItem.value("paths").toStringList()) {
                    QFile file(path);
                    if (!file.open(QIODevice::ReadOnly)) {
                        socket->disconnectFromHost();
                        return;
                    }
                    files.append(QVariantMap{{"type", "file"}, {"file_name", QFileInfo(file).fileName()},
                                             {"file_bytes", file.readAll()}});
                }
                sendItem["files"] = files;
            } else if (type == "image" || type == "file") {
                QFile file(filePath);
                if (file.open(QIODevice::ReadOnly)) {
                    const QFileInfo fileInfo(file);
                    if (type == "image") {
                        sendItem["img"] = file.readAll();
                    } else {
                        sendItem["file_name"] = fileInfo.fileName();
                        sendItem["file_bytes"] = file.readAll();
                    }
                    file.close();
                }
            }

            stream << sendItem;
            socket->write(block);
            socket->flush();
            socket->waitForBytesWritten(10000);
            socket->disconnectFromHost();
        });

        connect(socket, &QTcpSocket::errorOccurred, socket, [ipa](QAbstractSocket::SocketError error) {
            qWarning() << "[UdpServer] TCP send failed to" << ipa << ":" << error;
        });

        connect(socket, &QTcpSocket::disconnected, socket, &QTcpSocket::deleteLater);
    }
}

void UdpServer::sendInput(QVariantMap item) {
    QByteArray block;
    QDataStream stream(&block, QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_0);
    stream << item;

    for (const QVariant &device : std::as_const(ips)) {
        const QString ip = device.toMap().value("ip").toString();
        if (ip.isEmpty()) continue;

        QTcpSocket *socket = m_inputSockets.value(ip);
        if (!socket) {
            socket = new QTcpSocket(this);
            m_inputSockets.insert(ip, socket);
            connect(socket, &QTcpSocket::connected, this, [this, socket]() {
                socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
                socket->write(m_inputPending.take(socket));
            });
            connect(socket, &QTcpSocket::errorOccurred, this, [this, socket]() { dropInputSocket(socket); });
            connect(socket, &QTcpSocket::disconnected, this, [this, socket]() { dropInputSocket(socket); });
            socket->connectToHost(ip, peerPort);
        }

        if (socket->state() == QAbstractSocket::ConnectedState) {
            socket->write(block);
        } else {
            // Keystrokes typed while connecting follow once the connection is ready.
            QByteArray &pending = m_inputPending[socket];
            if (pending.size() + block.size() <= 256 * 1024) pending.append(block);
        }
    }

    if (!m_inputIdle) {
        m_inputIdle = new QTimer(this);
        m_inputIdle->setSingleShot(true);
        m_inputIdle->setInterval(30 * 1000);
        connect(m_inputIdle, &QTimer::timeout, this, &UdpServer::closeInputSockets);
    }
    m_inputIdle->start();
}

void UdpServer::dropInputSocket(QTcpSocket *socket) {
    m_inputSockets.remove(m_inputSockets.key(socket));
    m_inputPending.remove(socket);
    socket->disconnect(this);
    socket->deleteLater();
}

void UdpServer::closeInputSockets() {
    const QList<QTcpSocket *> sockets = m_inputSockets.values();
    m_inputSockets.clear();
    m_inputPending.clear();
    for (QTcpSocket *socket : sockets) {
        socket->disconnect(this);
        if (socket->state() == QAbstractSocket::UnconnectedState) {
            socket->deleteLater();
        } else {
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            socket->disconnectFromHost();
        }
    }
}

void UdpServer::Recive(QStringList data) { Q_UNUSED(data); }
QStringList UdpServer::Setup() { return QStringList(); }

