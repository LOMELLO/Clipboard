#ifndef BACKEND_H
#define BACKEND_H

#include <QObject>
#include <QtQml>
#include <QTimer>
#include <QDebug>
#include <QGuiApplication>
#include <QMimeData>
#include <QClipboard>
#include <QImage>
#include <QUrl>
#include <QFileInfo>
#include <QImage>
#include <QDir>
#include <QStandardPaths>
#include <QDateTime>
#include <QCryptographicHash>

#include <QCursor>

#include "NetworkManager.h"

class Backend : public QObject {
    Q_OBJECT // Позволяет классу использовать сигналы, слоты и систему свойств Qt

signals:
    void itemAdded(QVariant item); // Сигнал о добавлении объекта в буфер

public slots:
    //Функция вызываемая при изменениии буфера, автоматически проверяет файлы на повторы и их тип, добавляет в историю
    void onClipboardChanged();
    void handleRemoteData(QVariantMap data);

public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend();
    Q_INVOKABLE void copyToClip(QVariant data); // Копирование в буфер из клиента
    void checkClipboardNative(); // Обновление буфера для мака
    bool isDublicate(const QString &hash);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE QPoint getGlobalMousePos();
    QString generateHash(const QMimeData *mimeData);
    void processMimeData(const QMimeData *mimeData);
    NetworkManager* network() const { return m_network; }
    QString cacheDir() const { return m_cacheDir; }
    void addToHistoryDirectly(const QVariantMap &item) {
        m_history.prepend(item);
        emit itemAdded(item);
        if (m_history.size() > 50) m_history.removeLast();
    }

private:
    QVariantList m_history;
    QString m_cacheDir;
    NetworkManager *m_network;
    #ifdef Q_OS_MAC
    long m_lastChangeCount = -1; 
    int m_firstCount = 1;
    #endif
};

#endif
