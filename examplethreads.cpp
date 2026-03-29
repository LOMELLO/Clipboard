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

ExampleThreads::ExampleThreads(QString threadName) :
    name(threadName) { }

void ExampleThreads::run()
{
    // for (int i = 0; i <= 1000090; i++ ) {
    //     qDebug() << name << " " << i;
    // }

    NetworkScanner scanner;
    QStringList ips = scanner.scanNetwork();

}

