// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "bluetooth.h"
#include "network.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusVariant>
#include <QDBusVirtualObject>
#include <QTimer>

// Stand-ins for NetworkManager and BlueZ, with invented networks and devices, and for the input devices of KWin.
// The first two only go on a system bus that isn't the one of the computer: start() looks at its address.

namespace Nearby
{
using namespace Qt::StringLiterals;
inline const QString Nm = u"org.freedesktop.NetworkManager"_s, NmRoot = u"/org/freedesktop/NetworkManager"_s, Properties = u"org.freedesktop.DBus.Properties"_s, Objects = u"org.freedesktop.DBus.ObjectManager"_s;
inline const QString Blue = u"org.bluez"_s, Adapter = u"org.bluez.Adapter1"_s, Device = u"org.bluez.Device1"_s, Hci = u"/org/bluez/hci0"_s;
inline QString nm(const char *path) { return NmRoot + u'/' + QLatin1StringView(path); }
inline QVariant object(const QString &path) { return QVariant::fromValue(QDBusObjectPath(path)); }
inline bool isPrivate(const QByteArray &address) { return !address.isEmpty() && !address.contains("/run/dbus") && !address.contains("system_bus_socket") && !address.contains("/nonexistent"); }

class System : public QDBusVirtualObject
{
    Q_OBJECT

public:
    NmObjects net;
    QMap<QString, NmSettings> saved;
    QMap<QString, QString> passwords; // by saved network: what NetworkManager keeps
    BluezObjects blue;
    QStringList calls; // never a password
    QString wrong; // this password doesn't work
    QString given; // the last one
    bool byItself = false; // what is asked for also happens, for a look at it
    bool refuses = false, blocked = false;
    int next = 1;
    QString question = u"confirm"_s; // what the device wants to know when it is paired
    QString answered;

    QVariantMap &prop(const QString &path, const QString &interface) { return net[QDBusObjectPath(path)][interface]; }
    QVariantMap &device(const QString &path, const QString &interface = Device) { return blue[QDBusObjectPath(path)][interface]; }

    void point(const char *id, const char *name, int strength, uint security)
    {
        prop(nm(id), Nm + u".AccessPoint"_s) = {{u"Ssid"_s, QByteArray(name)}, {u"Strength"_s, QVariant::fromValue(uchar(strength))}, {u"Flags"_s, security ? 1U : 0U}, {u"WpaFlags"_s, 0U}, {u"RsnFlags"_s, security}};
        auto &radio = prop(nm("wifi"), Nm + u".Device.Wireless"_s);
        auto list = radio.value(u"AccessPoints"_s).value<QList<QDBusObjectPath>>();
        list << QDBusObjectPath(nm(id));
        radio[u"AccessPoints"_s] = QVariant::fromValue(list);
    }
    void keep(const QString &path, const NmSettings &settings)
    {
        saved[path] = settings;
        prop(path, Nm + u".Settings.Connection"_s) = {{u"Unsaved"_s, false}};
    }
    void keepWifi(const char *id, const char *name, const char *key, const QString &password, bool hidden = false)
    {
        NmSettings settings{{u"connection"_s, {{u"id"_s, QString::fromUtf8(name)}, {u"type"_s, u"802-11-wireless"_s}, {u"timestamp"_s, qulonglong(5)}}}, {u"802-11-wireless"_s, {{u"ssid"_s, QByteArray(name)}, {u"hidden"_s, hidden}}}};
        if (*key)
            settings[u"802-11-wireless-security"_s] = {{u"key-mgmt"_s, QString::fromLatin1(key)}};
        keep(nm(id), settings);
        passwords[nm(id)] = password;
    }
    void around(const char *id, const char *name, const char *icon, bool paired, bool connected, int battery = -1)
    {
        const QString path = Hci + u'/' + QLatin1StringView(id);
        device(path) = {{u"Name"_s, QString::fromUtf8(name)}, {u"Alias"_s, QString::fromUtf8(name)}, {u"Icon"_s, QString::fromLatin1(icon)}, {u"Paired"_s, paired}, {u"Connected"_s, connected}, {u"Trusted"_s, paired}};
        if (battery >= 0)
            device(path, u"org.bluez.Battery1"_s) = {{u"Percentage"_s, QVariant::fromValue(uchar(battery))}};
    }

    System()
    {
        qDBusRegisterMetaType<NmSettings>();
        qDBusRegisterMetaType<NmObjects>();
        qDBusRegisterMetaType<QList<QVariantMap>>();
        prop(NmRoot, Nm) = {{u"WirelessEnabled"_s, true}, {u"WirelessHardwareEnabled"_s, true}, {u"Connectivity"_s, 4U}};
        prop(nm("wifi"), Nm + u".Device"_s) = {{u"DeviceType"_s, 2U}, {u"State"_s, 30U}, {u"Interface"_s, u"wlan0"_s}, {u"ActiveConnection"_s, object(u"/"_s)}};
        prop(nm("wifi"), Nm + u".Device.Wireless"_s) = {{u"LastScan"_s, qlonglong(1)}, {u"ActiveAccessPoint"_s, object(u"/"_s)}};
        prop(nm("port"), Nm + u".Device"_s) = {{u"DeviceType"_s, 1U}, {u"State"_s, 30U}, {u"Interface"_s, u"eth0"_s}, {u"ActiveConnection"_s, object(u"/"_s)}};
        prop(nm("port"), Nm + u".Device.Wired"_s) = {{u"Carrier"_s, true}, {u"Speed"_s, 1000U}};
        prop(nm("ip"), Nm + u".IP4Config"_s) = {{u"AddressData"_s, QVariant::fromValue(QList<QVariantMap>{{{u"address"_s, u"192.0.2.17"_s}, {u"prefix"_s, 24U}}})}};
        point("ap1", "Lighthouse", 40, 0x100);
        point("ap2", "Lighthouse", 88, 0x100);
        point("ap3", "Café <b>Azul</b>", 64, 0);
        point("ap4", "Harbor Office", 52, 0x200);
        point("ap5", "Neighbors 5G", 31, 0x400);
        point("ap6", "", 99, 0);
        keepWifi("s/home", "Lighthouse", "wpa-psk", u"in\"vented;1:2\\3,4"_s);
        keepWifi("s/far", "Grandma's", "wpa-psk", u"another one"_s, true);
        keepWifi("s/open", "Library", "", {});
        blue[QDBusObjectPath(Hci)][Adapter] = {{u"Powered"_s, true}, {u"Discoverable"_s, false}, {u"Alias"_s, u"invented-laptop"_s}};
        around("dev_1", "Quiet Headphones", "audio-headset", true, true, 72);
        around("dev_2", "Travel Mouse", "input-mouse", true, false);
        around("dev_3", "Small Speaker", "audio-card", false, false);
        around("dev_4", "Pocket Phone", "phone", false, false);
        around("dev_5", "", "", false, false);
    }
    bool start()
    {
        if (!isPrivate(qgetenv("DBUS_SYSTEM_BUS_ADDRESS")))
            qFatal("not on this bus");
        // a connection of its own, or Qt would call it directly and not wait for an answer that takes a while
        m_bus = QDBusConnection::connectToBus(qEnvironmentVariable("DBUS_SYSTEM_BUS_ADDRESS"), u"stand-in"_s);
        return m_bus.registerVirtualObject(u"/"_s, this, QDBusConnection::SubPath) && m_bus.registerService(Nm) && m_bus.registerService(Blue);
    }

    ~System() override
    {
        m_bus.unregisterObject(u"/"_s, QDBusConnection::UnregisterTree);
        QDBusConnection::disconnectFromBus(u"stand-in"_s);
    }

    void tell(bool ofBlue = false) const // something changed: it is read again
    {
        auto message = QDBusMessage::createSignal(ofBlue ? u"/"_s : u"/org/freedesktop"_s, Objects, u"InterfacesAdded"_s);
        message << object(u"/"_s) << QVariant::fromValue(NmSettings());
        m_bus.send(message);
    }
    void state(const QString &active, uint state)
    {
        if (!net.contains(QDBusObjectPath(active)))
            return;
        prop(active, Nm + u".Connection.Active"_s)[u"State"_s] = state;
        tell();
    }
    void end(const QString &active)
    {
        net.remove(QDBusObjectPath(active));
        for (auto &one : net)
            for (auto &interface : one)
                if (interface.value(u"ActiveConnection"_s).value<QDBusObjectPath>().path() == active)
                    interface[u"ActiveConnection"_s] = object(u"/"_s);
        tell();
    }
    QString begin(const QString &connection, const QString &on)
    {
        const QString active = nm("a/") + QString::number(next++);
        prop(active, Nm + u".Connection.Active"_s) = {{u"Connection"_s, object(connection)}, {u"State"_s, 1U}, {u"Type"_s, saved.value(connection).value(u"connection"_s).value(u"type"_s).toString()}, {u"Ip4Config"_s, object(nm("ip"))}};
        if (on != "/"_L1) {
            if (const QString before = prop(on, Nm + u".Device"_s).value(u"ActiveConnection"_s).value<QDBusObjectPath>().path(); before.size() > 1)
                end(before);
            prop(on, Nm + u".Device"_s)[u"ActiveConnection"_s] = object(active);
        }
        tell();
        if (byItself)
            QTimer::singleShot(900, this, [this, active] { state(active, 2); });
        return active;
    }
    void wrongPassword() // the radio wants another one
    {
        auto message = QDBusMessage::createSignal(nm("wifi"), Nm + u".Device"_s, u"StateChanged"_s);
        message << 60U << 50U << 8U;
        m_bus.send(message);
    }

    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override
    {
        const QString path = message.path(), member = message.member(), last = path.section(u'/', -1);
        const auto with = message.arguments();
        const auto reply = [&](const QVariantList &values = {}) { return bus.send(message.createReply(values)); };
        const auto refuse = [&](const QString &error) { return bus.send(message.createErrorReply(error, u"no"_s)); };
        const auto pathAt = [&](int i) { return with.value(i).value<QDBusObjectPath>().path(); };
        if (member == "GetManagedObjects"_L1)
            return reply({path == "/"_L1 ? QVariant::fromValue(blue) : QVariant::fromValue(net)});
        if (path.startsWith("/org/bluez"_L1))
            return ofBlue(message, bus, reply, refuse);
        if (!path.startsWith(NmRoot))
            return false;
        if (member == "Set"_L1) {
            calls << u"set "_s + with.value(1).toString() + u' ' + with.value(2).value<QDBusVariant>().variant().toString();
            prop(path, with.value(0).toString())[with.value(1).toString()] = with.value(2).value<QDBusVariant>().variant();
            tell();
            return reply();
        }
        if (member == "RequestScan"_L1) {
            calls << u"scan"_s;
            QTimer::singleShot(byItself ? 1500 : 0, this, [this] {
                auto &radio = prop(nm("wifi"), Nm + u".Device.Wireless"_s);
                radio[u"LastScan"_s] = radio[u"LastScan"_s].toLongLong() + 1;
                tell();
            });
            return reply();
        }
        if (member == "ActivateConnection"_L1) {
            calls << u"activate "_s + pathAt(0).section(u'/', -1) + u' ' + pathAt(1).section(u'/', -1);
            return refuses ? refuse(Nm + u".UnknownConnection"_s) : reply({object(begin(pathAt(0), pathAt(1)))});
        }
        if (member == "AddAndActivateConnection"_L1) {
            const auto settings = qdbus_cast<NmSettings>(with.value(0));
            const QString made = nm("s/new") + QString::number(next++);
            calls << u"add "_s + QString::fromUtf8(settings.value(u"802-11-wireless"_s).value(u"ssid"_s).toByteArray()) + u' ' + settings.value(u"802-11-wireless-security"_s).value(u"key-mgmt"_s).toString();
            given = settings.value(u"802-11-wireless-security"_s).value(u"psk"_s).toString();
            keep(made, settings);
            passwords[made] = given;
            const QString active = begin(made, pathAt(1));
            if (!wrong.isEmpty() && given == wrong)
                QTimer::singleShot(100, this, [this] { wrongPassword(); });
            return reply({object(made), object(active)});
        }
        if (member == "DeactivateConnection"_L1) {
            calls << u"deactivate"_s;
            end(pathAt(0));
            return reply();
        }
        if (member == "GetSettings"_L1)
            return reply({QVariant::fromValue(saved.value(path))});
        if (member == "GetSecrets"_L1) {
            calls << u"secrets "_s + last;
            return refuses ? refuse(Nm + u".Settings.Connection.PermissionDenied"_s) : reply({QVariant::fromValue(NmSettings{{with.value(0).toString(), {{u"psk"_s, passwords.value(path)}}}})});
        }
        if (member == "Delete"_L1) {
            calls << u"delete "_s + last;
            saved.remove(path);
            net.remove(QDBusObjectPath(path));
            const auto all = net;
            for (auto it = all.cbegin(); it != all.cend(); ++it)
                if (it->value(Nm + u".Connection.Active"_s).value(u"Connection"_s).value<QDBusObjectPath>().path() == path)
                    end(it.key().path());
            tell();
            return reply();
        }
        return false;
    }

private:
    template<class Reply, class Refuse>
    bool ofBlue(const QDBusMessage &message, const QDBusConnection &bus, const Reply &reply, const Refuse &refuse)
    {
        const QString path = message.path(), member = message.member(), last = path.section(u'/', -1);
        const auto with = message.arguments();
        if (member == "Set"_L1) {
            const QString what = with.value(1).toString();
            const QVariant value = with.value(2).value<QDBusVariant>().variant();
            calls << last + u' ' + what + u' ' + value.toString();
            if (blocked)
                return refuse(u"org.bluez.Error.Blocked"_s);
            device(path, with.value(0).toString())[what] = value;
            tell(true);
            return reply();
        }
        calls << last + u' ' + member;
        if (member == "StartDiscovery"_L1) {
            for (auto it = blue.begin(); it != blue.end(); ++it)
                if (it->contains(Device) && !it->value(Device).value(u"Paired"_s).toBool())
                    (*it)[Device][u"RSSI"_s] = QVariant::fromValue(short(-60));
            tell(true);
        } else if (member == "RegisterAgent"_L1) {
            m_agent = with.value(0).value<QDBusObjectPath>().path();
            m_owner = message.service();
        } else if (member == "RemoveDevice"_L1) {
            blue.remove(with.value(0).value<QDBusObjectPath>());
            tell(true);
        } else if (member == "Connect"_L1 || member == "Disconnect"_L1) {
            if (refuses)
                return refuse(u"org.bluez.Error.Failed"_s);
            device(path)[u"Connected"_s] = member == "Connect"_L1;
            tell(true);
        } else if (member == "Pair"_L1) {
            const QString method = question == "confirm"_L1 ? u"RequestConfirmation"_s : question == "show"_L1 ? u"DisplayPasskey"_s : question == "pin"_L1 ? u"RequestPinCode"_s : u"RequestPasskey"_s;
            auto ask = QDBusMessage::createMethodCall(m_owner, m_agent, u"org.bluez.Agent1"_s, method);
            ask << object(path);
            if (question == "confirm"_L1 || question == "show"_L1)
                ask << 42917U;
            if (question == "show"_L1)
                ask << QVariant::fromValue(ushort(0));
            message.setDelayedReply(true);
            auto *call = new QDBusPendingCallWatcher(bus.asyncCall(ask, 60000), this);
            connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, message, path] {
                call->deleteLater();
                answered = call->isError() ? call->error().name() : call->reply().arguments().value(0).toString();
                if (question == "show"_L1 && byItself) // nobody types here
                    return;
                if (!call->isError()) {
                    device(path)[u"Paired"_s] = true;
                    tell(true);
                }
                m_bus.send(call->isError() ? message.createErrorReply(u"org.bluez.Error.AuthenticationRejected"_s, u"no"_s) : message.createReply());
            });
            return true;
        }
        return reply();
    }
    mutable QDBusConnection m_bus{QString()};
    QString m_agent, m_owner;
};

struct Area { // (dddd)
    double x, y, w, h;
};
inline QDBusArgument &operator<<(QDBusArgument &out, const Area &a)
{
    out.beginStructure();
    out << a.x << a.y << a.w << a.h;
    out.endStructure();
    return out;
}
inline const QDBusArgument &operator>>(const QDBusArgument &in, Area &a)
{
    in.beginStructure();
    in >> a.x >> a.y >> a.w >> a.h;
    in.endStructure();
    return in;
}
struct Extent { // (dd)
    double w, h;
};
inline QDBusArgument &operator<<(QDBusArgument &out, const Extent &a)
{
    out.beginStructure();
    out << a.w << a.h;
    out.endStructure();
    return out;
}
inline const QDBusArgument &operator>>(const QDBusArgument &in, Extent &a)
{
    in.beginStructure();
    in >> a.w >> a.h;
    in.endStructure();
    return in;
}

class Input : public QDBusVirtualObject // the devices of KWin, on the session bus
{
    Q_OBJECT

public:
    QMap<QString, QVariantMap> devices;
    QStringList calls;
    explicit Input(bool tablet = true)
    {
        qDBusRegisterMetaType<Area>();
        qDBusRegisterMetaType<Extent>();
        const QVariantMap common{{u"supportsPointerAcceleration"_s, true}, {u"pointerAcceleration"_s, 0.0}, {u"supportsPointerAccelerationProfileFlat"_s, true}, {u"supportsPointerAccelerationProfileAdaptive"_s, true},
            {u"pointerAccelerationProfileFlat"_s, false}, {u"pointerAccelerationProfileAdaptive"_s, true}, {u"supportsLeftHanded"_s, true}, {u"leftHanded"_s, false}, {u"supportsNaturalScroll"_s, true}, {u"naturalScroll"_s, false},
            {u"scrollFactor"_s, 1.0}, {u"pointer"_s, true}, {u"touchpad"_s, false}, {u"isVirtual"_s, false}, {u"enabled"_s, true}};
        const auto with = [&](const QString &id, QVariantMap device, const QVariantMap &more) {
            device.insert(more);
            device[u"sysName"_s] = id;
            devices[id] = device;
        };
        with(u"event3"_s, common, {{u"name"_s, u"Invented Mouse"_s}});
        with(u"event5"_s, common, {{u"name"_s, u"Invented Touchpad"_s}, {u"touchpad"_s, true}, {u"supportsDisableEvents"_s, true}, {u"tapFingerCount"_s, 3}, {u"tapToClick"_s, false}, {u"supportsClickMethodAreas"_s, true},
            {u"supportsClickMethodClickfinger"_s, true}, {u"clickMethodAreas"_s, true}, {u"clickMethodClickfinger"_s, false}, {u"supportsDisableWhileTyping"_s, true}, {u"disableWhileTyping"_s, true}});
        if (!tablet)
            return;
        with(u"event7"_s, {}, {{u"name"_s, u"Invented Tablet M Pen"_s}, {u"tabletTool"_s, true}, {u"deviceGroupId"_s, u"g1"_s}, {u"size"_s, QVariant::fromValue(Extent{216, 135})}, {u"supportsInputArea"_s, true}, {u"inputArea"_s, QVariant::fromValue(Area{0, 0, 1, 1})},
            {u"supportsLeftHanded"_s, true}, {u"leftHanded"_s, false}, {u"outputName"_s, QString()}, {u"mapToWorkspace"_s, false}, {u"pressureCurve"_s, u"0,0;1,1;"_s}, {u"defaultPressureCurve"_s, u"0,0;1,1;"_s}});
        with(u"event8"_s, {}, {{u"name"_s, u"Invented Tablet M Pad"_s}, {u"tabletPad"_s, true}, {u"deviceGroupId"_s, u"g1"_s}, {u"tabletPadButtonCount"_s, 4U}});
    }
    bool start(const QString &service)
    {
        auto bus = QDBusConnection::sessionBus();
        return bus.registerVirtualObject(u"/org/kde/KWin/InputDevice"_s, this, QDBusConnection::SubPath) && bus.registerService(service);
    }
    void plug(bool in, const QString &id)
    {
        auto message = QDBusMessage::createSignal(u"/org/kde/KWin/InputDevice"_s, u"org.kde.KWin.InputDeviceManager"_s, in ? u"deviceAdded"_s : u"deviceRemoved"_s);
        message << id;
        QDBusConnection::sessionBus().send(message);
    }
    QString introspect(const QString &) const override { return {}; }
    bool handleMessage(const QDBusMessage &message, const QDBusConnection &bus) override
    {
        const QString id = message.path().section(u'/', -1);
        const auto with = message.arguments();
        if (message.member() == "Get"_L1)
            return bus.send(message.createReply(QVariant::fromValue(QDBusVariant(QStringList(devices.keys())))));
        if (message.member() == "GetAll"_L1)
            return bus.send(message.createReply(devices.value(id)));
        if (message.member() != "Set"_L1)
            return false;
        const QString what = with.value(1).toString();
        QVariant value = with.value(2).value<QDBusVariant>().variant();
        if (value.canConvert<QDBusArgument>())
            value = QVariant::fromValue(qdbus_cast<Area>(value));
        const QString text = value.canConvert<Area>() ? QStringLiteral("%1 %2 %3 %4").arg(value.value<Area>().x).arg(value.value<Area>().y).arg(value.value<Area>().w).arg(value.value<Area>().h) : value.toString();
        calls << id + u' ' + what + u' ' + text;
        devices[id][what] = value;
        if (what == "pointerAccelerationProfileFlat"_L1)
            devices[id][u"pointerAccelerationProfileAdaptive"_s] = !value.toBool();
        if (what == "pointerAccelerationProfileAdaptive"_L1)
            devices[id][u"pointerAccelerationProfileFlat"_s] = !value.toBool();
        return bus.send(message.createReply());
    }
};
}
Q_DECLARE_METATYPE(Nearby::Area)
Q_DECLARE_METATYPE(Nearby::Extent)
