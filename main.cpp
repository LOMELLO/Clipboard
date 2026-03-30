// #include <QGuiApplication>
// #include <QQmlApplicationEngine>
// #include <QQmlContext>
// #include <QQuickWindow>
// #include <QDebug>
// #include <QFile>
// #include <QProcess>
// #include <QRegularExpression>
// #include <QNetworkInterface>
// #include <QThread>
// #include <QDateTime>
// #include "WindowEffects.h"
// #include <unistd.h>
// #include "backend.h"
// #include "server.h"
// #include <QUdpSocket>
// #include <QClipboard>
// #include <ip.h>


// int main(int argc, char *argv[]) {
//     qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    
//     QGuiApplication app(argc, argv);

//     UdpServer server;


//     QClipboard *clipbr = app.clipboard();

//     QQmlApplicationEngine engine;
//     WindowEffects windowEffects;
//     Backend backend;

//     engine.rootContext()->setContextProperty("windowEffects", &windowEffects);
//     engine.rootContext()->setContextProperty("backend", &backend);

//     QString qmlPath = QCoreApplication::applicationDirPath() + "/main.qml";
//     qDebug() << "Loading QML from:" << qmlPath;
    
//     if (!QFile::exists(qmlPath)) {
//         qCritical() << "QML file not found at:" << qmlPath;
//         return -1;
//     }
    
//     engine.load(QUrl::fromLocalFile(qmlPath));

//     if (engine.rootObjects().isEmpty()) {
//         qCritical() << "Failed to load QML file!";
//         return -1;
//     }

//     QObject *root = engine.rootObjects().first();
//     QQuickWindow *window = qobject_cast<QQuickWindow*>(root);

//     if (window) {
//         windowEffects.applyEffects(window);
//         window->show();
//     }
    
//     server.startServer(1234);

//     // clipbr -> clear();

//     // QString text = clipbr -> text();

//     // QObject::connect(clipbr, &QClipboard::dataChanged, [clipbr]() {
//     //     QString text = clipbr->text();
//     //     qDebug() << "UPDATE >>>>>>>>" << text;
//     // });

//     // if (! text.isEmpty()) {
//     //     bool flag = 0;

//     //     if (flag == 0) {
//     //         qDebug() << text;
//     //         server.sayHello();
    
//     //         clipbr -> clear();
//     //         flag = 1;
//     //     }

//     //     else {
//     //         QString text_new = clipbr -> text();
//     //         qDebug() << text_new;
//     //         server.sayHello();

//     //         clipbr -> clear();
//     //     }
//     // }

//     return app.exec();
// }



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
#include <unistd.h>
#include "backend.h"
#include "server.h"
#include <QUdpSocket>
#include <QClipboard>
#include <ip.h>
#include <QThread>
#include "examplethreads.h"
#include <reciver.h>
#include <fstream>

using namespace std;


int main(int argc, char *argv[]) {
    qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
    QGuiApplication app(argc, argv);
    
    // NetworkScanner scanner;
    // QStringList ips = scanner.scanNetwork();
    
    ExampleThreads threadA("test"); 

    QStringList IPS;
    
    UdpServer server(&IPS);

    server.startServer(1234);    

    QObject::connect(&DataHub::instance(), &DataHub::dataReceived, [&IPS](QStringList ips) {
        qDebug() << "Получено в main:" << ips;
        IPS.append(ips);
    });

    QObject::connect(&threadA, &QThread::finished, [&IPS, &server]() {
        qDebug() << "Поток threadA завершён";

        qDebug() << IPS;
        server.Recive(IPS);

        ofstream out("/home/danil/Documents/Clipboard/ips.txt");
    
        if (out.is_open()) {
            for (QString &ip : IPS)
            out << ip.toStdString() << endl;
        }
    
        out.close();
    });

    threadA.start();   

    QQmlApplicationEngine engine;
    WindowEffects windowEffects;
    Backend backend(&server);

    engine.rootContext()->setContextProperty("windowEffects", &windowEffects);
    engine.rootContext()->setContextProperty("backend", &backend);

    engine.load(QUrl(QStringLiteral("qrc:/Clipboard/main.qml")));

    QObject *root = engine.rootObjects().first();
    QQuickWindow *window = qobject_cast<QQuickWindow*>(root);

    if (window) {
        windowEffects.applyEffects(window);
        window->show();
    }

    return app.exec();
}

