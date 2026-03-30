#include "examplethreads.h"
#include <QDebug>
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
#include <QFuture>
#include <QtConcurrent/QtConcurrentRun> 


ExampleThreads::ExampleThreads(QString threadName) :
    name(threadName) { }

void ExampleThreads::run()
{
    // for (int i = 0; i <= 1000090; i++ ) {
    //     qDebug() << name << " " << i;
    // }

    QVector<QFuture<void>> futures;
    NetworkScanner *scanner = new NetworkScanner();

    for (int arg = 1; arg < 51; arg++) {  
        QFuture<void> future = QtConcurrent::run([scanner, arg]() {
            scanner->scanNetwork(arg * 5);
        });
        futures.append(future); 
    }

    for (auto &future : futures) {
        future.waitForFinished();
    }

    // emit Data(&ips);

}

