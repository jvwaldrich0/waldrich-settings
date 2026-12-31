// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QRectF>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// Mice, touchpads and graphics tablets, as KWin has them: it says what each one can, takes a change at once and keeps it.
// Only KWin on Wayland has this, also for a window that runs through Xwayland.
class Pointers : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(bool known READ known NOTIFY changed) // KWin answered, or can't
    Q_PROPERTY(bool available READ available NOTIFY changed) // there is a KWin that has this
    Q_PROPERTY(QVariantList mice READ mice NOTIFY changed) // each with the properties of org.kde.KWin.InputDevice
    Q_PROPERTY(QVariantList touchpads READ touchpads NOTIFY changed)
    Q_PROPERTY(QVariantList tablets READ tablets NOTIFY changed) // the pen and the pad of one tablet are one: { name, pen, pad }
    Q_PROPERTY(QStringList screens READ screens NOTIFY changed)

public:
    explicit Pointers(QObject *parent);

    bool known() const { return m_known; }
    bool available() const { return m_available; }
    QVariantList mice() const;
    QVariantList touchpads() const;
    QVariantList tablets() const;
    QStringList screens() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void set(const QString &device, const QString &property, const QVariant &value); // device: its sysName
    Q_INVOKABLE void setArea(const QString &device, qreal x, qreal y, qreal width, qreal height); // of the tablet that is used, in parts of 1
    Q_INVOKABLE void setScreen(const QString &device, const QString &screen); // "" for the one with the window in use, "*" for all together
    // What a button does: "" for what the app makes of it, "Disabled", or a shortcut such as "Ctrl+Z"
    Q_INVOKABLE QString button(bool pen, const QString &tablet, int number) const;
    Q_INVOKABLE void setButton(bool pen, const QString &tablet, int number, const QString &action);

    static QString service; // for the tests

Q_SIGNALS:
    void changed();
    void failed(const QString &text);

private:
    void read(const QStringList &names);

    QList<QVariantMap> m_devices;
    QTimer m_soon;
    bool m_known = false, m_available = false;
};
