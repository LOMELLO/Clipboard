#ifndef UDPSERVER_H
#define UDPSERVER_H

#include <QObject>
#include <QUdpSocket>

class UdpServer : public QObject
{
    Q_OBJECT
public:
    explicit UdpServer(QObject *parent = nullptr);
    bool startServer(quint16 port);
    void sayHello();  // Added this method

private slots:
    void readPendingDatagrams();  // Renamed from readyRead for clarity

private:
    QUdpSocket *udpSocket;
};

#endif