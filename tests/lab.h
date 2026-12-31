// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

// A home of its own with invented groups, colors and tools. Nothing of the person who runs the tests is read or written.
struct Lab {
    QTemporaryDir dir;
    QString path(const QString &name = {}) const { return dir.filePath(name); }
    QString read(const QString &name) const
    {
        QFile file(path(name));
        return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()) : QString();
    }
    void write(const QString &name, const QByteArray &text, bool program = false) const
    {
        QDir().mkpath(path(name).section(u'/', 0, -2));
        QFile file(path(name) + QStringLiteral(".new"));
        if (!file.open(QIODevice::WriteOnly) || file.write(text) != text.size())
            qFatal("%s can't be written", qPrintable(name));
        if (program)
            file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        file.close();
        QFile::remove(path(name));
        file.rename(path(name));
    }
    void group(const char *id, const char *parent, const char *name, int weight) const
    {
        write(QStringLiteral("share/systemsettings/categories/%1.desktop").arg(QLatin1StringView(id)),
            QByteArray("[Desktop Entry]\nType=Service\nX-KDE-System-Settings-Category=") + id + "\nX-KDE-System-Settings-Parent-Category=" + parent + "\nX-KDE-Weight=" + QByteArray::number(weight) + "\nIcon=preferences-system\nName=" + name + "\n");
    }
    Lab()
    {
        for (const auto &[name, folder] : {std::pair("HOME", ""), {"XDG_CONFIG_HOME", "config"}, {"XDG_DATA_HOME", "data"}, {"XDG_STATE_HOME", "state"}, {"XDG_CACHE_HOME", "cache"}, {"XDG_CONFIG_DIRS", "none"}, {"XDG_DATA_DIRS", "share"}, {"PATH", "bin"}})
            qputenv(name, path(QLatin1StringView(folder)).toUtf8());
        qputenv("LANG", "C.UTF-8");
        qunsetenv("LANGUAGE");
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", "unix:path=/nonexistent");
        qputenv("QT_QPA_PLATFORM", "offscreen");
        qputenv("QT_QPA_PLATFORMTHEME", "none");
        qputenv("QT_QUICK_BACKEND", "software");
        qputenv("QT_QUICK_CONTROLS_STYLE", "Basic");
        group("input", "", "Input & Output", 10);
        group("display", "input", "Display", 20);
        group("system", "", "System", 100);
        group("session", "system", "Session", 10);
        group("empty", "", "Empty", 5);
        group("round", "around", "Round", 1);
        group("around", "round", "Around", 1);
    }
    // The bus of the test is the one of the system too: nothing gets to the real one
    static void systemBus()
    {
        const QByteArray bus = qgetenv("DBUS_SESSION_BUS_ADDRESS");
        if (bus.isEmpty() || bus.contains("/run/user"))
            qFatal("the tests want a bus of their own");
        qputenv("DBUS_SYSTEM_BUS_ADDRESS", bus);
    }
    static void onlyFakes() { QCoreApplication::setLibraryPaths({QStringLiteral(FAKES)}); }
};
