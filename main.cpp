#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QDebug>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QNetworkInterface>
#include <QThread>
#include <QDateTime>
#include "WindowEffects.h"
#include "backend.h"
#include "server.h"
#include <QUdpSocket>
#include <QClipboard>


class NetworkScanner : public QObject {
    Q_OBJECT

private:
    QStringList foundDevices;
    
    QString getNetworkPrefix() {
        QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
        
        for (const QNetworkInterface& iface : interfaces) {
            if (!(iface.flags() & QNetworkInterface::IsUp) ||
                (iface.flags() & QNetworkInterface::IsLoopBack)) {
                continue;
            }
            
            QList<QNetworkAddressEntry> entries = iface.addressEntries();
            for (const QNetworkAddressEntry& entry : entries) {
                QHostAddress ip = entry.ip();

                qDebug() << ">>>>>>>>>>>>>>>>>>>>>>>>" << entries << ip;

                if (ip.protocol() == QAbstractSocket::IPv4Protocol && 
                    !ip.isLoopback()) {
                    
                    QString ipString = ip.toString();
                    
                    if (ipString.startsWith("192.168.")) {

                        QStringList parts = ipString.split('.');
                        parts.removeLast();
                        qDebug() << "Using interface:" << iface.humanReadableName() 
                                 << "IP:" << ipString;
                        return parts.join('.');
                    }
                }
            }
        }
        
        return "";
    }
    
    bool pingDevice(const QString& ip) {
        QProcess ping;
        
        #ifdef Q_OS_WIN
            ping.start("ping", QStringList() << "-n" << "1" << "-w" << "500" << ip);
        #else
            ping.start("ping", QStringList() << "-c" << "1" << "-W" << "1" << ip);
        #endif
        
        ping.waitForFinished(1500);
        
        return ping.exitCode() == 0;
    }
    
    QString getHostname(const QString& ip) {
        QHostAddress address(ip);
        QString hostname = address.toString();
        
        #ifndef Q_OS_WIN
            QProcess arp;
            arp.start("arp", QStringList() << "-n" << ip);
            arp.waitForFinished(500);
            QString output = arp.readAllStandardOutput();
            
            QRegularExpression regex("\\s+([0-9a-fA-F:]{17})");
            QRegularExpressionMatch match = regex.match(output);
            if (match.hasMatch()) {
                QString mac = match.captured(1);
                return mac;
            }
        #endif
        
        return hostname;
    }
    
public:
    NetworkScanner() {
        foundDevices.clear();
    }
    
    void scanNetwork() {

        QString networkPrefix = getNetworkPrefix();
        if (networkPrefix.isEmpty()) {
            qDebug() << " Could not determine local network!";
            return;
        }
        
        qDebug() << "\nNetwork:" << networkPrefix + ".0/24";
        qDebug() << " Scanning IPs from" << networkPrefix + ".1 to" << networkPrefix + ".254";
        
        QDateTime startTime = QDateTime::currentDateTime();
        
        QList<QString> aliveIPs;
        
        for (int i = 1; i <= 254; i++) {
            QString ip = QString("%1.%2").arg(networkPrefix).arg(i);
            
            if (i % 10 == 0) {
                qDebug() << " Progress:" << i << "/254 IPs scanned...";
                // QCoreApplication::processEvents();
            }
            
            if (pingDevice(ip)) {
                aliveIPs.append(ip);
                
                QString hostname = getHostname(ip);

                qDebug() << hostname;

                
                qDebug().quote() << QString("  ✓ [%1] %2").arg(ip, 15)
                                   << "deviceType"
                                   << hostname;
            }
        }
        
        QDateTime endTime = QDateTime::currentDateTime();
        int elapsedMs = startTime.msecsTo(endTime);
        
        qDebug() << "\n━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━";
        qDebug() << " SCAN COMPLETE";
        qDebug() << " Time elapsed:" << (elapsedMs / 1000) << "seconds";
        qDebug() << " Active devices found:" << aliveIPs.count();
        qDebug() << "━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━\n";
        
        if (aliveIPs.isEmpty()) {
            qDebug() << "  No devices found. Possible reasons:";
            qDebug() << "   Firewall blocking ICMP (ping)";
            qDebug() << "   Devices in sleep mode";
            qDebug() << "   Wrong network interface";
        } else {
            qDebug() << " Found" << aliveIPs.count() << "active device(s):";
            for (const QString& ip : aliveIPs) {
                qDebug().noquote() << "   →" << ip;
            }
        }
        
        qDebug() << "\n============================================================\n";
    }
    

};

int main(int argc, char *argv[]) {
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    
    QGuiApplication app(argc, argv);
    
    // NetworkScanner scanner;
    // scanner.scanNetwork();

    UdpServer server;
    
    server.startServer(1234);
    server.sayHello();

    // QClipboard *clipbr = app.clipboard();

    // clipbr -> setText("test");

    // if (! text.isEmpty()) {
    //     qDebug() << text;
    // }

    QQmlApplicationEngine engine;
    WindowEffects windowEffects;
    Backend backend;

    engine.rootContext()->setContextProperty("windowEffects", &windowEffects);
    engine.rootContext()->setContextProperty("backend", &backend);

    QString qmlPath = QCoreApplication::applicationDirPath() + "/main.qml";
    qDebug() << "Loading QML from:" << qmlPath;
    
    if (!QFile::exists(qmlPath)) {
        qCritical() << "QML file not found at:" << qmlPath;
        return -1;
    }
    
    engine.load(QUrl::fromLocalFile(qmlPath));

    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Failed to load QML file!";
        return -1;
    }

    QObject *root = engine.rootObjects().first();
    QQuickWindow *window = qobject_cast<QQuickWindow*>(root);

    if (window) {
        windowEffects.applyEffects(window);
        window->show();
    }

    return app.exec();
}

#include "main.moc"

