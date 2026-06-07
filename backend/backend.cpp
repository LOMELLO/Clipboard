#include "backend.h"

#include <QBuffer>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qnativeinterface.h>
#include <jni.h>

static Backend *s_backendInstance = nullptr;

static void notifyClipboardServiceQtStarted()
{
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        return;
    }

    QJniObject::callStaticMethod<void>(
        "com/clipboard/app/ClipboardService",
        "notifyQtStarted",
        "(Landroid/content/Context;)V",
        context.object<jobject>());
}

static void notifyClipboardServiceQtStopped()
{
    QJniObject::callStaticMethod<void>(
        "com/clipboard/app/ClipboardService",
        "notifyQtStopped",
        "()V");
}
#endif

Backend::Backend(QObject *parent) : QObject(parent){
    QString tempPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    m_cacheDir = tempPath + "/ClipboardHistory_Cache";
    QDir().mkpath(m_cacheDir);

#ifdef Q_OS_ANDROID
    s_backendInstance = this;
    notifyClipboardServiceQtStarted();
#endif

    QClipboard *clipboard = QGuiApplication::clipboard();
    connect(clipboard, &QClipboard::dataChanged, this, &Backend::onClipboardChanged);

    m_network = new NetworkManager(this);
    connect(m_network, &NetworkManager::dataReceived, this, &Backend::handleRemoteData);

// Таймер для обновления буфера на мак
#ifdef Q_OS_MAC
    QTimer *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &Backend::checkClipboardNative);
    timer->start(500);
#endif
}

Backend::~Backend(){
#ifdef Q_OS_ANDROID
    if (s_backendInstance == this) {
        s_backendInstance = nullptr;
        notifyClipboardServiceQtStopped();
    }
#endif

    // Отчистка папки в temp
    QDir dir(m_cacheDir);
    if (dir.exists()){
        dir.removeRecursively();
        qDebug() << "Cleaned up...";
    }
}

void Backend::handleRemoteData(QVariantMap data){
    QClipboard *clipboard = QGuiApplication::clipboard();

    if (data["type"].toString() == "image"){
        QByteArray rawData = data["raw_data"].toByteArray();
        QString hash = QCryptographicHash::hash(rawData, QCryptographicHash::Md5).toHex();
        QString path = m_cacheDir + QString("/remote_%1.png").arg(hash);

        QFile file(path);
        if (file.open(QIODevice::WriteOnly)){
            file.write(rawData);
            file.close();
            clipboard->setImage(QImage(path));
        }
    }
    else{
        clipboard->setText(data["data"].toString());
    }
}

void Backend::copyToClip(QVariant itemData){
    QVariantMap map = itemData.toMap();
    QClipboard *clipboard = QGuiApplication::clipboard();
    QString path = map["data"].toString();

    if (map["type"].toString() == "image" && QFile::exists(path)) {
        QMimeData *mimeData = new QMimeData();
        mimeData->setUrls({ QUrl::fromLocalFile(path) });

        QImage img(path);
        if (!img.isNull()) {
            mimeData->setImageData(img);
        }

        clipboard->setMimeData(mimeData);
    } 
    else{
        clipboard->setText(map["data"].toString());
    }
}

bool Backend::isDublicate(const QString &hash) {
    if (hash.contains(m_cacheDir)) return true;
    for (const QVariant &v : m_history) {
        if (v.toMap()["hash"].toString() == hash) {
            return true;
        }
    }
    return false;
}

QString Backend::generateHash(const QMimeData *mimeData){
    if (mimeData->hasUrls() && !mimeData->urls().first().toLocalFile().isEmpty()) {
        QString path = mimeData->urls().first().toLocalFile();
        QFileInfo fileInfo(path);
        QString suffix = fileInfo.suffix().toLower();
        QStringList imageExtensions = {"png", "jpg", "jpeg", "gif", "bmp", "ico", "webp"};
        
        if (imageExtensions.contains(suffix)) {
            return path;
        }
        return QString();
    }
    
    if (mimeData->hasImage()) {
        QImage img = qvariant_cast<QImage>(mimeData->imageData());
        if (img.isNull()) return QString();

        qint64 totalSize = img.sizeInBytes();
        int sampleSize = qMin(totalSize, (qint64)4096);

        QByteArray data;
        data.append(reinterpret_cast<const char *>(&totalSize), sizeof(totalSize));
        data.append(reinterpret_cast<const char *>(img.bits()), sampleSize);

        return QCryptographicHash::hash(data, QCryptographicHash::Md5).toHex();
    }
    
    if (mimeData->hasText()) {
        return mimeData->text();
    }

    return QString();
}

void Backend::onClipboardChanged(){
    QClipboard *clipboard = QGuiApplication::clipboard();
    const QMimeData *mimeData = clipboard->mimeData();
    processMimeData(mimeData);
}

void Backend::processMimeData(const QMimeData *mimeData){
    if (mimeData == nullptr) return;
    QString hash = generateHash(mimeData);
    if (hash.isEmpty()) return;
    if (isDublicate(hash)) return;
    QVariantMap item;
    item["hash"] = hash;
    item["time"] = QDateTime::currentDateTime().toString("HH:mm");
    QByteArray data;

    if (mimeData->hasUrls()  && !mimeData->urls().first().toLocalFile().isEmpty()){
        QString path = mimeData->urls().first().toLocalFile();
        QFileInfo fileInfo(path);
        QString name = fileInfo.fileName();
        item["type"] = "image";
        item["data"] = path;
        item["name"] = name;
        item["preview"] = QUrl::fromLocalFile(path).toString();
    }

    else if (mimeData->hasImage()){
        QString name = QString("img_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
        QString path = m_cacheDir + "/" + name;
        QImage img = qvariant_cast<QImage>(mimeData->imageData());

        QBuffer buffer(&data);
        buffer.open(QIODevice::WriteOnly);
        img.save(&buffer, "PNG");

        QFile file(path);
        if (file.open(QIODevice::WriteOnly)){
            file.write(data);
            file.close();
        }

        item["type"] = "image";
        item["data"] = path;
        item["name"] = name;
        item["preview"] = QUrl::fromLocalFile(path).toString();
    }

    else if (mimeData->hasText()){
        QString text = mimeData->text();
        item["type"] = "text";
        item["data"] = text;
        item["name"] = text.simplified();
        item["preview"] = text;
    }

    if (!item.isEmpty()){
        m_history.prepend(item);
        emit itemAdded(item);
        
        if (m_history.size() > 50)
            m_history.removeLast();

        QVariantMap networkItem = item;
        if (item["type"] == "image")
        {
            if (!data.isEmpty()) {
                networkItem["raw_data"] = data;
            } 
            else {
                QFile file(item["data"].toString());
                if (file.open(QIODevice::ReadOnly)) {
                    networkItem["raw_data"] = file.readAll();
                    file.close();
                }
            }
        }
        
        // Отправка сети работает в основном потоке, если вызов идет из onClipboardChanged
        m_network->broadcastClipboard(networkItem);
    }
}

#ifdef Q_OS_ANDROID
extern "C" JNIEXPORT jboolean JNICALL
Java_com_clipboard_app_ClipboardService_isQtReady(JNIEnv *, jclass)
{
    return s_backendInstance != nullptr; // Убрали зависимость от qGuiApp для фонового режима
}

extern "C" JNIEXPORT void JNICALL
Java_com_clipboard_app_ClipboardService_sendTextToQt(JNIEnv *env, jclass, jstring text)
{
    if (text == nullptr || s_backendInstance == nullptr) {
        return;
    }

    const char *chars = env->GetStringUTFChars(text, nullptr);
    if (chars == nullptr) {
        return;
    }

    QString qtText = QString::fromUtf8(chars);
    env->ReleaseStringUTFChars(text, chars);

    // 1. СТРЕЛЯЕМ В СЕТЬ МГНОВЕННО (В текущем фоновом потоке JNI)
    QMimeData mimeData;
    mimeData.setText(qtText);
    
    QString hash = s_backendInstance->generateHash(&mimeData);
    if (!hash.isEmpty() && !s_backendInstance->isDublicate(hash)) {
        QVariantMap networkItem;
        networkItem["hash"] = hash;
        networkItem["time"] = QDateTime::currentDateTime().toString("HH:mm");
        networkItem["type"] = "text";
        networkItem["data"] = qtText;
        networkItem["name"] = qtText.simplified();
        networkItem["preview"] = qtText;

        // Отправка пакета без промедлений!
        s_backendInstance->m_network->broadcastClipboard(networkItem);

        // 2. А обновление UI (истории) закидываем в очередь интерфейса, пускай обновится при разворачивании
        QMetaObject::invokeMethod(s_backendInstance, [networkItem]() {
            s_backendInstance->m_history.prepend(networkItem);
            emit s_backendInstance->itemAdded(networkItem);
            if (s_backendInstance->m_history.size() > 50)
                s_backendInstance->m_history.removeLast();
        }, Qt::QueuedConnection);
    }
}

extern "C" JNIEXPORT void JNICALL
Java_com_clipboard_app_ClipboardService_sendImageToQt(JNIEnv *env, jclass, jbyteArray imageBytes)
{
    if (imageBytes == nullptr || s_backendInstance == nullptr) {
        return;
    }

    const jsize length = env->GetArrayLength(imageBytes);
    if (length <= 0) {
        return;
    }

    QByteArray data;
    data.resize(length);
    env->GetByteArrayRegion(imageBytes, 0, length, reinterpret_cast<jbyte *>(data.data()));

    // Обработка картинки в фоновом потоке JNI
    QImage image;
    if (!image.loadFromData(data)) {
        return;
    }

    QMimeData mimeData;
    mimeData.setImageData(image);

    QString hash = s_backendInstance->generateHash(&mimeData);
    if (!hash.isEmpty() && !s_backendInstance->isDublicate(hash)) {
        
        // Для сохранения файла в кэш нам нужен m_cacheDir, делаем это прямо тут
        QString name = QString("img_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
        QString path = s_backendInstance->m_cacheDir + "/" + name;
        
        QFile file(path);
        if (file.open(QIODevice::WriteOnly)){
            file.write(data);
            file.close();
        }

        QVariantMap networkItem;
        networkItem["hash"] = hash;
        networkItem["time"] = QDateTime::currentDateTime().toString("HH:mm");
        networkItem["type"] = "image";
        networkItem["data"] = path;
        networkItem["name"] = name;
        networkItem["preview"] = QUrl::fromLocalFile(path).toString();
        networkItem["raw_data"] = data;

        // Выстрел картинкой в сеть прямо из фона!
        s_backendInstance->m_network->broadcastClipboard(networkItem);

        // Обновление UI списка (когда приложение проснется)
        QMetaObject::invokeMethod(s_backendInstance, [networkItem]() {
            s_backendInstance->m_history.prepend(networkItem);
            emit s_backendInstance->itemAdded(networkItem);
            if (s_backendInstance->m_history.size() > 50)
                s_backendInstance->m_history.removeLast();
        }, Qt::QueuedConnection);
    }
}
#endif

void Backend::clearHistory(){
    m_history.clear();
}

QPoint Backend::getGlobalMousePos() {
    return QCursor::pos();
}