// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QObject>
#include <QVariantMap>

// Stand-ins for the services of the system that know about power, with an invented laptop. Never on the real system bus.

using ProfileList = QList<QVariantMap>;
Q_DECLARE_METATYPE(ProfileList)

inline void tellChanged(const QString &path, const QString &interface, const QVariantMap &what)
{
    auto message = QDBusMessage::createSignal(path, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"));
    message << interface << what << QStringList();
    QDBusConnection::systemBus().send(message);
}

class FakeProfiles : public QObject // power-profiles-daemon, and tuned with its translator
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.UPower.PowerProfiles")
    Q_PROPERTY(QString ActiveProfile READ active WRITE setActive)
    Q_PROPERTY(QString PerformanceDegraded MEMBER degraded)
    Q_PROPERTY(QString PerformanceInhibited MEMBER none)
    Q_PROPERTY(ProfileList Profiles MEMBER profiles)
    Q_PROPERTY(ProfileList ActiveProfileHolds MEMBER holds)
    Q_PROPERTY(QStringList Actions MEMBER actions)

public:
    QString now = QStringLiteral("balanced"), degraded, none;
    ProfileList profiles{{{QStringLiteral("Profile"), QStringLiteral("power-saver")}}, {{QStringLiteral("Profile"), QStringLiteral("balanced")}}, {{QStringLiteral("Profile"), QStringLiteral("performance")}}}, holds;
    QStringList actions, asked;
    static QString path() { return QStringLiteral("/org/freedesktop/UPower/PowerProfiles"); }
    QString active() const { return now; }
    void setActive(const QString &profile)
    {
        asked << profile;
        now = profile;
        tellChanged(path(), QStringLiteral("org.freedesktop.UPower.PowerProfiles"), {{QStringLiteral("ActiveProfile"), profile}});
    }
};

class FakeDevice : public QObject // of UPower
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.UPower.Device")
    Q_PROPERTY(uint Type MEMBER type)
    Q_PROPERTY(bool PowerSupply MEMBER supply)
    Q_PROPERTY(bool IsPresent MEMBER present)
    Q_PROPERTY(bool IsRechargeable MEMBER present)
    Q_PROPERTY(QString Model MEMBER model)
    Q_PROPERTY(QString Vendor MEMBER vendor)
    Q_PROPERTY(QString NativePath MEMBER model)
    Q_PROPERTY(QString Serial MEMBER vendor)
    Q_PROPERTY(double Percentage MEMBER percent)
    Q_PROPERTY(double Capacity MEMBER capacity)
    Q_PROPERTY(double Energy MEMBER energy)
    Q_PROPERTY(double EnergyFull MEMBER full)
    Q_PROPERTY(double EnergyFullDesign MEMBER design)
    Q_PROPERTY(double EnergyRate MEMBER rate)
    Q_PROPERTY(double Voltage MEMBER voltage)
    Q_PROPERTY(uint State MEMBER state)
    Q_PROPERTY(uint Technology MEMBER one)
    Q_PROPERTY(uint WarningLevel MEMBER one)
    Q_PROPERTY(uint BatteryLevel MEMBER one)
    Q_PROPERTY(int ChargeCycles MEMBER cycles)
    Q_PROPERTY(qlonglong TimeToEmpty MEMBER toEmpty)
    Q_PROPERTY(qlonglong TimeToFull MEMBER toFull)
    Q_PROPERTY(bool Online MEMBER present)

public:
    using QObject::QObject;
    uint type = 2, state = 2, one = 1;
    bool supply = true, present = true;
    QString model = QStringLiteral("BAT0"), vendor = QStringLiteral("Invented");
    double percent = 64, capacity = 87, energy = 32, full = 50, design = 57, rate = 9, voltage = 11.4;
    int cycles = 312;
    qlonglong toEmpty = 12600, toFull = 0;
};

class FakePower : public QObject // UPower
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.UPower")
    Q_PROPERTY(bool OnBattery MEMBER battery)
    Q_PROPERTY(bool LidIsPresent MEMBER lid)
    Q_PROPERTY(bool LidIsClosed MEMBER closed)
    Q_PROPERTY(QString DaemonVersion MEMBER version)

public:
    bool battery = true, lid = true, closed = false;
    QString version = QStringLiteral("1.91.0");
    QList<QDBusObjectPath> devices;

public Q_SLOTS:
    QList<QDBusObjectPath> EnumerateDevices() { return devices; }
    QDBusObjectPath GetDisplayDevice() { return devices.value(0, QDBusObjectPath(QStringLiteral("/"))); }
    QString GetCriticalAction() { return QStringLiteral("HybridSleep"); }

Q_SIGNALS:
    void DeviceAdded(const QDBusObjectPath &device);
    void DeviceRemoved(const QDBusObjectPath &device);
};

// All of them at their names. The battery is devices[0], the mouse devices[1].
struct FakeSystem {
    FakeProfiles profiles;
    FakePower power;
    FakeDevice battery, mouse;
    bool start()
    {
        qRegisterMetaType<ProfileList>();
        qDBusRegisterMetaType<ProfileList>();
        mouse.type = 5;
        mouse.supply = false;
        mouse.model = QStringLiteral("Wireless Mouse");
        mouse.percent = 9;
        mouse.capacity = 100;
        mouse.cycles = -1;
        mouse.toEmpty = 0;
        const QString root = QStringLiteral("/org/freedesktop/UPower");
        power.devices = {QDBusObjectPath(root + QStringLiteral("/devices/battery_BAT0")), QDBusObjectPath(root + QStringLiteral("/devices/mouse_1"))};
        auto bus = QDBusConnection::systemBus();
        const auto all = QDBusConnection::ExportAllContents;
        return bus.registerObject(FakeProfiles::path(), &profiles, all) && bus.registerObject(root, &power, all) && bus.registerObject(power.devices[0].path(), &battery, all)
            && bus.registerObject(power.devices[1].path(), &mouse, all) && bus.registerService(QStringLiteral("org.freedesktop.UPower")) && bus.registerService(QStringLiteral("org.freedesktop.UPower.PowerProfiles"));
    }
};
