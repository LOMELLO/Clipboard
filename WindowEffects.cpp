#include "WindowEffects.h"
#include <QQuickWindow>
#include <QGuiApplication>
#include <QPalette>
#include <QColor>
#include <QProcess>
#include <QSettings>
#include <QFile>
#include <QDebug>

WindowEffects::WindowEffects(QObject *parent) : QObject(parent) {}

bool WindowEffects::isSystemDarkTheme() {
    // Проверка через QSettings для KDE
    QSettings kdeSettings("kdeglobals", QSettings::IniFormat);
    kdeSettings.beginGroup("General");
    QString colorScheme = kdeSettings.value("ColorScheme", "").toString();
    if (!colorScheme.isEmpty()) {
        if (colorScheme.contains("dark", Qt::CaseInsensitive) ||
            colorScheme.contains("Dark", Qt::CaseInsensitive)) {
            return true;
        }
    }
    
    // Проверка через gsettings для GNOME
    QProcess process;
    process.start("gsettings", QStringList() << "get" << "org.gnome.desktop.interface" << "gtk-theme");
    process.waitForFinished();
    QString theme = process.readAllStandardOutput();
    if (theme.contains("dark", Qt::CaseInsensitive) ||
        theme.contains("Dark", Qt::CaseInsensitive)) {
        return true;
    }
    
    // Проверка через переменные окружения (исправленная версия)
    QByteArray desktop = qgetenv("XDG_CURRENT_DESKTOP");
    if (!desktop.isEmpty()) {
        // Преобразуем QByteArray в QString для contains
        QString desktopStr = QString::fromLocal8Bit(desktop);
        if (desktopStr.contains("KDE", Qt::CaseInsensitive)) {
            QFile plasmaTheme("/etc/xdg/kdeglobals");
            if (plasmaTheme.exists()) {
                QSettings plasma(plasmaTheme.fileName(), QSettings::IniFormat);
                plasma.beginGroup("KDE");
                QString themeName = plasma.value("widgetStyle", "").toString();
                if (themeName.contains("dark", Qt::CaseInsensitive)) {
                    return true;
                }
            }
        }
    }
    
    // Проверка через палитру (надежный способ)
    QPalette palette = QGuiApplication::palette();
    QColor windowColor = palette.color(QPalette::Window);
    int brightness = (windowColor.red() * 299 + windowColor.green() * 587 + windowColor.blue() * 114) / 1000;
    return (brightness < 128);
}

void WindowEffects::applyEffects(QObject *rootObject) {
    QQuickWindow *window = qobject_cast<QQuickWindow *>(rootObject);
    if (!window) return;

    bool isDark = isSystemDarkTheme();
    QColor bgColor = isDark ? QColor(32, 32, 32, 250) : QColor(240, 243, 249, 250);
    
    window->setColor(bgColor);
    window->setProperty("_KDE_NET_WM_BLUR_BEHIND_REGION", true);
    window->setOpacity(0.98);
}

