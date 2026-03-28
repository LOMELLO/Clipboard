#ifndef UDPSERVER_H
#define UDPSERVER_H

#include <QObject>
#include <QUdpSocket>

class UdpServer : public QObject
{
    Q_OBJECT
public:
    explicit UdpServer(QStringList *ips, QObject *parent = nullptr);
    bool startServer(quint16 port);
    void sayHello(); 

private slots:
    void readPendingDatagrams();

private:
    QUdpSocket *udpSocket;
    QStringList *ips;
    QStringList *Setup(); 

};

#endif