#include "server.h"
#include <QHostAddress>
#include <QUdpSocket>
#include <QClipboard>
#include <QtWidgets>
#include <QClipboard>


UdpServer::UdpServer(QObject *parent) : 
    QObject(parent)
{
    udpSocket = new QUdpSocket(this);
    
    connect(udpSocket, &QUdpSocket::readyRead, 
            this, &UdpServer::readPendingDatagrams);
}

bool UdpServer::startServer(quint16 port)
{
    bool result = udpSocket->bind(QHostAddress::Any, port);
    
    if (result) {
        qDebug() << "Server started on port" << port;
    } else {
        qDebug() << "Failed to bind to port" << port;
    }
    
    return result;
}

void UdpServer::sayHello()
{
    QByteArray data;
    QClipboard *clipboard = QApplication::clipboard();

    QString clipboardText = clipboard->text();

    // data.append(clipboardText);

    data = clipboardText.toUtf8(); 
    
    // Send to localhost on port 1234
    udpSocket->writeDatagram(data, QHostAddress::LocalHost, 1234);

    // For broadcasting, you would use:
    // udpSocket->writeDatagram(data, QHostAddress::Broadcast, 1234);
    
    qDebug() << "Sent message";
}

void copyToClipboard(const QString &text) {
    QClipboard *clipboard = QApplication::clipboard();
    clipboard -> setText(text); 
}

void UdpServer::readPendingDatagrams()
{
    char string[1024];

    while (udpSocket->hasPendingDatagrams()) {
        // Create a buffer big enough to hold the incoming datagram
        QByteArray buffer;
        buffer.resize(udpSocket->pendingDatagramSize());

        QClipboard *clipboard = QApplication::clipboard();
        
        QHostAddress sender;
        quint16 senderPort;
        
        // Read the datagram
        udpSocket->readDatagram(buffer.data(), buffer.size(),
                                &sender, &senderPort);
        
        qDebug() << "Received datagram from:" << sender.toString() 
                 << "port:" << senderPort;
        qDebug() << "Data:" << buffer;

        if (clipboard -> text() == buffer) {} 
        else {copyToClipboard(buffer); }
        
        // Optional: Echo back to sender
        // udpSocket->writeDatagram("Received: " + buffer, sender, senderPort);
    }
}
