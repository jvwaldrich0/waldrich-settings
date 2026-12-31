// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <KPluginMetaData>
#include <KQuickConfigModule>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QVariantList>
#include <memory>
#include <QtQml/qqmlregistration.h>


class QDBusMessage;

// The page Power. When the screen goes off, when the computer sleeps, the lid, the button and the charge limit are read
// and written by the module of Plasma itself, without its interface: so what Plasma starts with, what this computer has
// and the way to PowerDevil are the same as in System Settings. The power profile and the batteries come from the system.
class Power : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("")
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profileChanged) // [{ id, name, glyph }], empty when the system has none
    Q_PROPERTY(QString profile READ profile NOTIFY profileChanged)
    Q_PROPERTY(QString profileNote READ profileNote NOTIFY profileChanged) // why it is slower than chosen, or who holds it
    Q_PROPERTY(QVariantList batteries READ batteries NOTIFY batteriesChanged) // [{ name, own, glyph, percent, state, health, cycles }]

    Q_PROPERTY(bool ready READ ready NOTIFY changed) // the module is there
    Q_PROPERTY(QString problem READ problem NOTIFY changed) // why what is below doesn't count, "" when all is well
    Q_PROPERTY(QVariantList supplies READ supplies NOTIFY changed) // [{ id, name }]: mains and battery, or one without a name
    Q_PROPERTY(bool hasLid READ hasLid NOTIFY changed)
    Q_PROPERTY(bool hasButton READ hasButton NOTIFY changed)
    Q_PROPERTY(int chargeLimit READ chargeLimit NOTIFY changed) // in percent, -1 when the hardware has none
    Q_PROPERTY(bool canConserve READ canConserve NOTIFY changed) // some have only a switch for it
    Q_PROPERTY(bool conserves READ conserves NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)

public:
    explicit Power(QObject *parent);
    ~Power() override;

    void watch(const KPluginMetaData &module, const std::shared_ptr<QQmlEngine> &engine); // while the page is open
    void rest();

    QVariantList profiles() const;
    QString profile() const { return m_profile; }
    QString profileNote() const;
    QVariantList batteries() const { return m_batteries; }
    bool ready() const { return m_module; }
    QString problem() const;
    QVariantList supplies() const;
    bool hasLid() const { return is("isLidPresent"); }
    bool hasButton() const { return is("isPowerButtonPresent"); }
    int chargeLimit() const;
    bool canConserve() const { return is("isBatteryConservationModeSupported") && chargeLimit() < 0; }
    bool conserves() const;
    bool busy() const { return m_busy; }

    Q_INVOKABLE void setProfile(const QString &profile);
    Q_INVOKABLE QVariantMap settings(const QString &supply) const; // { dim, off, sleep: seconds, 0 is never; sleepAction, lid, button }
    Q_INVOKABLE QVariantList choices(const QString &what) const; // of "sleep", "lid" and "button": [{ value, name }]
    Q_INVOKABLE void set(const QString &supply, const QString &what, int value);
    Q_INVOKABLE void setChargeLimit(int percent);
    Q_INVOKABLE void setConserves(bool on);

Q_SIGNALS:
    void profileChanged();
    void batteriesChanged();
    void changed();
    void failed(const QString &text);

private Q_SLOTS:
    void profileTold(const QString &interface, const QVariantMap &what, const QStringList &gone);
    void batteryTold();
    void readBatteries();

private:
    bool is(const char *property) const;
    QObject *supply(const QString &id) const;
    QObject *outside() const; // what the hardware keeps, not a file
    void save();
    void readProfile();
    void listen(bool on);

    std::shared_ptr<QQmlEngine> m_engine;
    QPointer<KQuickConfigModule> m_module;
    QString m_service, m_path, m_profile, m_degraded;
    QStringList m_profiles, m_holds;
    QVariantList m_batteries;
    bool m_busy = false, m_watching = false, m_asked = false;
};
