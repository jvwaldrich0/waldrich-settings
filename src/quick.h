// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "look.h"

#include <KConfigWatcher>
#include <QColor>
#include <QObject>
#include <QProcess>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

class QWidget;

// What the first page shows and changes. With the look of Waldrich in use, it goes through waldrich-look, the one
// definition that the bar, the dock and the theme follow. Without it, through the tools of Plasma.
class Quick : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(bool hasLook READ hasLook CONSTANT) // waldrich-look is installed
    Q_PROPERTY(bool look READ look NOTIFY changed) // and in use
    Q_PROPERTY(bool highContrast READ highContrast NOTIFY changed)
    Q_PROPERTY(bool automatic READ automatic NOTIFY changed) // Plasma changes light and dark by itself, by the hour
    Q_PROPERTY(QString accent READ accent NOTIFY changed) // a name of waldrich-look, "wallpaper", "#rrggbb", or "" for the one of the color scheme
    Q_PROPERTY(QVariantList accents READ accents NOTIFY changed) // [{ id, name, dark, light }]
    Q_PROPERTY(bool hasDesktop READ hasDesktop NOTIFY wallpaperChanged) // Plasma's desktop runs, so the wallpaper can be changed
    Q_PROPERTY(QString wallpaper READ wallpaper NOTIFY wallpaperChanged) // the path of the one on the main screen, "" when it isn't a picture
    Q_PROPERTY(QUrl wallpaperPicture READ wallpaperPicture NOTIFY wallpaperChanged)
    Q_PROPERTY(QVariantList wallpapers READ wallpapers NOTIFY wallpapersChanged) // [{ path, name, picture }]
    Q_PROPERTY(bool hasBar READ hasBar CONSTANT)
    Q_PROPERTY(bool hasDock READ hasDock CONSTANT)
    Q_PROPERTY(bool barRuns READ barRuns NOTIFY runningChanged)
    Q_PROPERTY(bool dockRuns READ dockRuns NOTIFY runningChanged)
    Q_PROPERTY(QString working READ working NOTIFY workingChanged) // what is being changed now: "mode", "accent", "wallpaper", "look" or ""

public:
    explicit Quick(QWidget *window);

    bool hasLook() const { return !m_tool.isEmpty(); }
    bool look() const { return !m_look.look().isEmpty(); }
    bool highContrast() const { return m_look.look().value(QStringLiteral("highContrast")).toBool(); }
    bool automatic() const;
    QString accent() const;
    QVariantList accents() const;
    bool hasDesktop() const { return m_hasDesktop; }
    QString wallpaper() const { return m_wallpaper; }
    QUrl wallpaperPicture() const;
    QVariantList wallpapers() const { return m_wallpapers; }
    bool hasBar() const;
    bool hasDock() const;
    bool barRuns() const;
    bool dockRuns() const;
    QString working() const { return m_working; }

    Q_INVOKABLE void setDark(bool dark);
    Q_INVOKABLE void setAccent(const QString &accent);
    Q_INVOKABLE void pickAccent();
    Q_INVOKABLE void setWallpaper(const QString &path);
    Q_INVOKABLE void pickWallpaper();
    Q_INVOKABLE void setLook(bool on);
    Q_INVOKABLE void openBar();
    Q_INVOKABLE void openDock();

    // The scheme to go to for the other mode: the twin of the one in use, or the one of Breeze
    static QString twin(const QString &scheme, bool dark, const QHash<QString, bool> &all); // all: name, and whether it is dark
    static QVariantList findWallpapers(const QStringList &folders);
    static QUrl pictureOf(const QString &path); // a small one, where the wallpaper brings it

public Q_SLOTS:
    void refresh(); // what is only read when the page is seen

Q_SIGNALS:
    void changed();
    void wallpaperChanged();
    void wallpapersChanged();
    void workingChanged();
    void runningChanged();
    void failed(const QString &text);

private:
    struct Step {
        QString program;
        QStringList arguments;
    };
    void run(const QString &what, const QList<Step> &steps);
    void next();
    void readWallpaper();
    QString scheme() const;

    QWidget *const m_window;
    Look m_look;
    const QString m_tool;
    KConfigWatcher::Ptr m_globals;
    QProcess m_process;
    QList<Step> m_steps;
    QString m_working, m_wallpaper, m_plugin;
    QVariantList m_wallpapers;
    bool m_hasDesktop = false;
};
