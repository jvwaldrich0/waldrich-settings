// SPDX-License-Identifier: MIT
#include "network.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <Prison/Barcode>
#include <algorithm>
#include <pwd.h>
#include <unistd.h>

namespace
{
const QString kNm = QStringLiteral("org.freedesktop.NetworkManager");
const QString kNmPath = QStringLiteral("/org/freedesktop/NetworkManager");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kObjects = QStringLiteral("org.freedesktop.DBus.ObjectManager");
const QString kDevice = kNm + QStringLiteral(".Device");
const QString kWired = kDevice + QStringLiteral(".Wired");
const QString kWireless = kDevice + QStringLiteral(".Wireless");
const QString kStatistics = kDevice + QStringLiteral(".Statistics");
const QString kPoint = kNm + QStringLiteral(".AccessPoint");
const QString kActive = kNm + QStringLiteral(".Connection.Active");
const QString kSaved = kNm + QStringLiteral(".Settings.Connection");
const QString kIp4 = kNm + QStringLiteral(".IP4Config");
const QString kWifiType = QStringLiteral("802-11-wireless");
const QString kKeys = QStringLiteral("802-11-wireless-security");

// NMDeviceState, NMActiveConnectionState and NMDeviceStateReason.
enum { DeviceUnmanaged = 10, DeviceUnavailable = 20, DeviceConfig = 50, DeviceNeedAuth = 60, DeviceFailed = 120 };
enum { Activating = 1, Activated = 2, Deactivating = 3, Deactivated = 4 };
constexpr uint kNoSecrets = 7;
// NM80211ApSecurityFlags.
constexpr uint kPsk = 0x100, k8021x = 0x200, kSae = 0x400, kOwe = 0x800, kOweTransition = 0x1000;

QString text(const QVariantMap &from, const char *key) { return from.value(QLatin1String(key)).toString(); }
QString objectPath(const QVariantMap &from, const char *key)
{
    const QString path = from.value(QLatin1String(key)).value<QDBusObjectPath>().path();
    return path == QLatin1String("/") ? QString() : path;
}
QStringList objectPaths(const QVariantMap &from, const char *key)
{
    QStringList out;
    const auto list = qdbus_cast<QList<QDBusObjectPath>>(from.value(QLatin1String(key)));
    for (const QDBusObjectPath &p : list)
        out.append(p.path());
    return out;
}
QVariant pathOrNone(const QString &path) { return QVariant::fromValue(QDBusObjectPath(path.isEmpty() ? QStringLiteral("/") : path)); }
QString login()
{
    const passwd *me = getpwuid(getuid());
    return me ? QString::fromLocal8Bit(me->pw_name) : QString();
}
}

Network::Network(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<NmSettings>();
    qDBusRegisterMetaType<NmObjects>();
    qDBusRegisterMetaType<QList<QVariantMap>>();
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(150);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Network::refresh);
    // Every access point's signal goes up and down all the time.
    m_signalTimer.setSingleShot(true);
    m_signalTimer.setInterval(5000);
    connect(&m_signalTimer, &QTimer::timeout, this, &Network::refresh);
    m_scanTimer.setSingleShot(true);
    m_scanTimer.setInterval(15000);
    connect(&m_scanTimer, &QTimer::timeout, this, &Network::scanningChanged);
}

void Network::watch(bool on)
{
    if (on == m_watching)
        return;
    m_watching = on;
    auto bus = QDBusConnection::systemBus();
    const auto turn = [&](const QString &path, const QString &interface, const QString &signal, const char *slot) {
        on ? bus.connect(kNm, path, interface, signal, this, slot) : bus.disconnect(kNm, path, interface, signal, this, slot);
    };
    // An empty path matches every object.
    turn(QString(), kProps, QStringLiteral("PropertiesChanged"), SLOT(onPropertiesChanged(QString, QVariantMap, QStringList, QDBusMessage)));
    turn(QString(), kDevice, QStringLiteral("StateChanged"), SLOT(onDeviceState(uint, uint, uint, QDBusMessage)));
    turn(QString(), kSaved, QStringLiteral("Updated"), SLOT(onSettingsUpdated(QDBusMessage)));
    for (const auto &signal : {QStringLiteral("InterfacesAdded"), QStringLiteral("InterfacesRemoved")})
        turn(QStringLiteral("/org/freedesktop"), kObjects, signal, SLOT(onObjectsChanged()));
    if (on) {
        refresh();
        return;
    }
    m_refreshTimer.stop();
    m_signalTimer.stop();
    m_scanTimer.stop();
    cancelPrompt();
    endShare();
    // What was being connected goes on without this window.
    m_attempts.clear();
    m_failed.clear();
    m_saved.clear();
    m_reading.clear();
    m_objects.clear();
    show();
}

QString Network::security(uint flags, uint wpa, uint rsn)
{
    const uint all = wpa | rsn;
    if (all & (kPsk | kSae))
        return QStringLiteral("password");
    if (all & k8021x)
        return QStringLiteral("other");
    if (all & (kOwe | kOweTransition))
        return QStringLiteral("open");
    // Privacy without WPA: WEP.
    return (flags & 1) || all ? QStringLiteral("other") : QStringLiteral("open");
}

QString Network::keyType(uint wpa, uint rsn)
{
    const uint all = wpa | rsn;
    return all & kPsk ? QStringLiteral("wpa-psk") : all & kSae ? QStringLiteral("sae") : all & kOwe ? QStringLiteral("owe") : QString();
}

void Network::onPropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &, const QDBusMessage &)
{
    if (interface == kStatistics)
        return;
    if (interface == kPoint || (interface == kWireless && changed.size() == 1 && changed.contains(QStringLiteral("Bitrate")))) {
        if (!m_signalTimer.isActive())
            m_signalTimer.start();
        return;
    }
    onObjectsChanged();
}

void Network::onObjectsChanged()
{
    // Connecting changes a lot at once: one reading for all of it.
    if (!m_refreshTimer.isActive())
        m_refreshTimer.start();
}

void Network::onSettingsUpdated(const QDBusMessage &message)
{
    readSaved(message.path());
}

void Network::onDeviceState(uint now, uint before, uint reason, const QDBusMessage &message)
{
    if (message.path() != m_wifiDevice)
        return;
    // Asking for a key again once it has tried one: the password was wrong.
    if (!((now == DeviceNeedAuth && before == DeviceConfig) || (now == DeviceFailed && reason == kNoSecrets)))
        return;
    for (auto it = m_attempts.cbegin(); it != m_attempts.cend(); ++it) {
        if (it->made.isEmpty())
            continue;
        const QString name = it.key();
        ended(name, false);
        ask(name, true);
        return;
    }
}

void Network::call(const QString &path, const QString &interface, const QString &method, const QVariantList &arguments,
                          std::function<void(const QDBusMessage &)> done)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(kNm, path, interface, method);
    msg.setArguments(arguments);
    // A network saved for everyone on this computer needs the administrator's password to change.
    msg.setInteractiveAuthorizationAllowed(true);
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg, 120000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [watcher, done] {
        watcher->deleteLater();
        if (done)
            done(watcher->reply());
    });
}

void Network::refresh()
{
    m_refreshTimer.stop();
    m_signalTimer.stop();
    call(QStringLiteral("/org/freedesktop"), kObjects, QStringLiteral("GetManagedObjects"), {}, [this](const QDBusMessage &reply) {
        if (!m_watching)
            return;
        read(reply.type() == QDBusMessage::ReplyMessage ? qdbus_cast<NmObjects>(reply.arguments().value(0)) : NmObjects());
    });
}

void Network::readSaved(const QString &path)
{
    m_reading.insert(path);
    call(path, kSaved, QStringLiteral("GetSettings"), {}, [this, path](const QDBusMessage &reply) {
        if (!m_reading.remove(path)) // the page was left
            return;
        Saved saved;
        if (reply.type() == QDBusMessage::ReplyMessage) {
            const auto settings = qdbus_cast<NmSettings>(reply.arguments().value(0));
            const QVariantMap connection = settings.value(QStringLiteral("connection"));
            saved.id = text(connection, "id");
            saved.type = text(connection, "type");
            saved.used = connection.value(QStringLiteral("timestamp")).toULongLong();
            // Not a hotspot of this computer's own.
            if (text(settings.value(kWifiType), "mode") != QLatin1String("ap"))
                saved.ssid = settings.value(kWifiType).value(QStringLiteral("ssid")).toByteArray();
            saved.hidden = settings.value(kWifiType).value(QStringLiteral("hidden")).toBool();
            saved.key = text(settings.value(kKeys), "key-mgmt");
        }
        m_saved.insert(path, saved);
        show();
    });
}

void Network::read(const NmObjects &objects)
{
    m_objects = objects;
    for (auto it = m_saved.begin(); it != m_saved.end();)
        it = objects.contains(QDBusObjectPath(it.key())) ? std::next(it) : m_saved.erase(it);
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QString path = it.key().path();
        if (it->contains(kSaved) && !m_saved.contains(path) && !m_reading.contains(path))
            readSaved(path);
    }
    // How our own tries went.
    const auto attempts = m_attempts;
    for (auto it = attempts.cbegin(); it != attempts.cend(); ++it) {
        if (it->active.isEmpty())
            continue;
        const int state = objects.value(QDBusObjectPath(it->active)).value(kActive).value(QStringLiteral("State")).toInt();
        if (state == Activated)
            m_attempts.remove(it.key());
        else if (state != Activating)
            ended(it.key(), true);
    }
    show();
}

void Network::show()
{
    const auto at = [this](const QString &path, const QString &interface) {
        return path.isEmpty() ? QVariantMap() : m_objects.value(QDBusObjectPath(path)).value(interface);
    };
    const QVariantMap manager = at(kNmPath, kNm);
    m_available = !manager.isEmpty();
    m_wifiOn = manager.value(QStringLiteral("WirelessEnabled")).toBool();
    m_wifiBlocked = m_available && !manager.value(QStringLiteral("WirelessHardwareEnabled")).toBool();
    const uint connectivity = manager.value(QStringLiteral("Connectivity")).toUInt();
    m_internet = connectivity == 4 ? QStringLiteral("full") : connectivity == 3 || connectivity == 1 ? QStringLiteral("limited")
        : connectivity == 2 ? QStringLiteral("portal") : QString();

    const auto address = [&](const QVariantMap &active) {
        const auto list = qdbus_cast<QList<QVariantMap>>(at(objectPath(active, "Ip4Config"), kIp4).value(QStringLiteral("AddressData")));
        return list.isEmpty() ? QString() : text(list.first(), "address");
    };

    // What's up.
    m_active.clear();
    for (auto it = m_objects.cbegin(); it != m_objects.cend(); ++it) {
        const QVariantMap active = it->value(kActive);
        if (active.isEmpty() || active.value(QStringLiteral("State")).toInt() == Deactivated)
            continue;
        m_active.insert(objectPath(active, "Connection"), it.key().path());
    }
    const auto state = [&](QVariantMap &item, const QString &key, const QVariantMap &active) {
        const int now = active.value(QStringLiteral("State")).toInt();
        const bool connected = now == Activated;
        if (connected)
            m_failed.remove(key);
        // On its way out it's still connected, for the text to tell which way it's going.
        item.insert(QStringLiteral("connected"), connected || now == Deactivating);
        item.insert(QStringLiteral("busy"), now == Activating || now == Deactivating || (!connected && m_attempts.contains(key)));
        item.insert(QStringLiteral("failed"), m_failed.contains(key));
        item.insert(QStringLiteral("address"), connected ? address(active) : QString());
    };

    m_wifiDevice.clear();
    m_points.clear();
    QVariantList wired;
    QVariantMap wifiActive;
    for (auto it = m_objects.cbegin(); it != m_objects.cend(); ++it) {
        const QVariantMap device = it->value(kDevice);
        const uint deviceState = device.value(QStringLiteral("State")).toUInt();
        if (device.isEmpty() || deviceState <= DeviceUnmanaged)
            continue;
        const QString path = it.key().path();
        const QVariantMap active = at(objectPath(device, "ActiveConnection"), kActive);
        const uint type = device.value(QStringLiteral("DeviceType")).toUInt();
        if (type == 1) {
            const QVariantMap port = it->value(kWired);
            QVariantMap item{{QStringLiteral("path"), path},
                             {QStringLiteral("name"), text(device, "Interface")},
                             {QStringLiteral("plugged"), port.value(QStringLiteral("Carrier")).toBool()},
                             {QStringLiteral("speed"), port.value(QStringLiteral("Speed")).toInt()}};
            state(item, path, active);
            wired.append(item);
        } else if (type == 2 && m_wifiDevice.isEmpty()) {
            m_wifiDevice = path;
            wifiActive = active;
            const QVariantMap radio = it->value(kWireless);
            const QString current = objectPath(radio, "ActiveAccessPoint");
            const qlonglong last = radio.value(QStringLiteral("LastScan")).toLongLong();
            if (last != m_lastScan) {
                m_lastScan = last;
                endScan();
            }
            const QStringList points = objectPaths(radio, "AccessPoints");
            for (const QString &p : points) {
                const QVariantMap ap = at(p, kPoint);
                const QByteArray ssid = ap.value(QStringLiteral("Ssid")).toByteArray();
                const QString name = QString::fromUtf8(ssid);
                // Hidden networks have no name, or one of zeros.
                if (ssid.isEmpty() || ssid.count('\0') == ssid.size())
                    continue;
                const uint wpa = ap.value(QStringLiteral("WpaFlags")).toUInt(), rsn = ap.value(QStringLiteral("RsnFlags")).toUInt();
                const Point found{ssid, p, security(ap.value(QStringLiteral("Flags")).toUInt(), wpa, rsn), keyType(wpa, rsn), int(ap.value(QStringLiteral("Strength")).toUInt())};
                const auto known = m_points.constFind(name);
                if (known == m_points.cend() || p == current || (known->path != current && found.strength > known->strength))
                    m_points.insert(name, found);
            }
        }
    }

    // The networks in reach, and the saved ones that aren't.
    QMap<QString, QString> saved;
    for (auto it = m_saved.cbegin(); it != m_saved.cend(); ++it) {
        if (!it->ssid.isEmpty())
            saved.insert(QString::fromUtf8(it->ssid), it.key());
    }
    const QString wifiUp = QString::fromUtf8(m_saved.value(objectPath(wifiActive, "Connection")).ssid);
    QStringList names;
    if (m_wifiOn && !m_wifiDevice.isEmpty()) {
        names = m_points.keys();
        for (auto it = saved.cbegin(); it != saved.cend(); ++it) {
            if (!names.contains(it.key()))
                names.append(it.key());
        }
    }
    QVariantList wifi;
    static const QStringList shareable{QString(), QStringLiteral("none"), QStringLiteral("owe"), QStringLiteral("wpa-psk"), QStringLiteral("sae")};
    for (const QString &name : std::as_const(names)) {
        const Point point = m_points.value(name);
        QVariantMap item{{QStringLiteral("name"), name},
                         {QStringLiteral("strength"), point.strength},
                         {QStringLiteral("security"), point.path.isEmpty() ? QStringLiteral("open") : point.security},
                         {QStringLiteral("minimum"), point.key == QLatin1String("wpa-psk") ? 8 : 1},
                         {QStringLiteral("known"), saved.contains(name)},
                         {QStringLiteral("canShare"), saved.contains(name) && shareable.contains(m_saved.value(saved.value(name)).key)}};
        state(item, name, name == wifiUp ? wifiActive : QVariantMap());
        wifi.append(item);
    }
    const auto rank = [](const QVariant &v) {
        const QVariantMap n = v.toMap();
        const int strength = n.value(QStringLiteral("strength")).toInt();
        if (n.value(QStringLiteral("connected")).toBool())
            return 3000;
        // In steps, for the list not to be shuffled by every small change.
        return strength < 0 ? -1 : (n.value(QStringLiteral("known")).toBool() ? 1000 : 0) + strength / 20;
    };
    std::stable_sort(wifi.begin(), wifi.end(), [&](const QVariant &a, const QVariant &b) {
        const int x = rank(a), y = rank(b);
        return x != y ? x > y : text(a.toMap(), "name").localeAwareCompare(text(b.toMap(), "name")) < 0;
    });

    const auto up = [](const QVariantList &list) {
        return std::any_of(list.cbegin(), list.cend(), [](const QVariant &v) { return v.toMap().value(QStringLiteral("connected")).toBool(); });
    };
    m_wifi = wifi;
    m_wired = wired;
    // NetworkManager prefers the cable too.
    m_way = up(wired) ? QStringLiteral("wired") : up(wifi) ? QStringLiteral("wifi") : QString();
    Q_EMIT changed();
}

void Network::setWifiOn(bool on)
{
    call(kNmPath, kProps, QStringLiteral("Set"), {kNm, QStringLiteral("WirelessEnabled"), QVariant::fromValue(QDBusVariant(on))});
}

void Network::scan()
{
    if (scanning() || !m_wifiOn || m_wifiDevice.isEmpty())
        return;
    m_scanTimer.start();
    Q_EMIT scanningChanged();
    call(m_wifiDevice, kWireless, QStringLiteral("RequestScan"), {QVariantMap()}, [this](const QDBusMessage &reply) {
        // It refuses one right after another; the list is fresh then.
        if (reply.type() == QDBusMessage::ErrorMessage)
            endScan();
    });
}

void Network::endScan()
{
    if (!scanning())
        return;
    m_scanTimer.stop();
    Q_EMIT scanningChanged();
}

void Network::activate(const QString &key, const QString &connection, const QString &device, const QString &point)
{
    m_failed.remove(key);
    m_attempts.insert(key, {});
    show();
    call(kNmPath, kNm, QStringLiteral("ActivateConnection"), {pathOrNone(connection), pathOrNone(device), pathOrNone(point)},
         [this, key](const QDBusMessage &reply) { started(key, reply, false); });
}

void Network::started(const QString &key, const QDBusMessage &reply, bool made)
{
    if (reply.type() == QDBusMessage::ErrorMessage) {
        ended(key, true);
        show();
        return;
    }
    const QString connection = made ? reply.arguments().value(0).value<QDBusObjectPath>().path() : QString();
    const QString active = reply.arguments().value(made ? 1 : 0).value<QDBusObjectPath>().path();
    // Called off in the meantime.
    if (!m_attempts.contains(key)) {
        if (made)
            call(connection, kSaved, QStringLiteral("Delete"), {});
        else
            deactivate(active);
        return;
    }
    m_attempts.insert(key, {active, connection});
    // It may be up, or have failed, by now.
    refresh();
}

void Network::ended(const QString &key, bool failed)
{
    const Attempt attempt = m_attempts.take(key);
    if (failed)
        m_failed.insert(key);
    if (!attempt.made.isEmpty())
        call(attempt.made, kSaved, QStringLiteral("Delete"), {});
}

void Network::deactivate(const QString &active)
{
    call(kNmPath, kNm, QStringLiteral("DeactivateConnection"), {pathOrNone(active)});
}

void Network::toggleWifi(const QString &name)
{
    const auto it = std::find_if(m_wifi.cbegin(), m_wifi.cend(), [&](const QVariant &v) { return text(v.toMap(), "name") == name; });
    if (it == m_wifi.cend())
        return;
    const QVariantMap network = it->toMap();
    // The most recently used, when there's more than one for the same network.
    QString connection;
    for (auto s = m_saved.cbegin(); s != m_saved.cend(); ++s) {
        if (QString::fromUtf8(s->ssid) != name || s->ssid.isEmpty())
            continue;
        if (m_active.contains(s.key())) {
            const QString active = m_active.value(s.key());
            ended(name, false);
            deactivate(active);
            return;
        }
        if (connection.isEmpty() || s->used > m_saved.value(connection).used)
            connection = s.key();
    }
    if (network.value(QStringLiteral("busy")).toBool()) {
        ended(name, false);
        show();
        return;
    }
    const Point point = m_points.value(name);
    // A saved one out of reach may be hidden: worth a try.
    if (!connection.isEmpty())
        activate(name, connection, m_wifiDevice, point.path);
    else if (point.security == QLatin1String("password"))
        ask(name, false);
    else if (point.security == QLatin1String("other"))
        Q_EMIT needsMore();
    else {
        m_prompt = {{QStringLiteral("name"), name}};
        join(QString());
    }
}

void Network::ask(const QString &name, bool wrong)
{
    m_prompt = {{QStringLiteral("name"), name},
                {QStringLiteral("minimum"), m_points.value(name).key == QLatin1String("wpa-psk") ? 8 : 1},
                {QStringLiteral("wrong"), wrong}};
    Q_EMIT promptChanged();
    show();
}

void Network::cancelPrompt()
{
    if (m_prompt.isEmpty())
        return;
    m_prompt.clear();
    Q_EMIT promptChanged();
}

void Network::join(const QString &password)
{
    const QString name = text(m_prompt, "name");
    const Point point = m_points.value(name);
    if (name.isEmpty())
        return;
    cancelPrompt();
    if (point.path.isEmpty()) {
        // Gone out of reach while the password was typed.
        m_failed.insert(name);
        show();
        return;
    }
    // Saved for this user alone, like Plasma does: that takes no administrator's password.
    NmSettings settings{{QStringLiteral("connection"),
                         {{QStringLiteral("id"), name},
                          {QStringLiteral("type"), kWifiType},
                          {QStringLiteral("permissions"), QStringList{QStringLiteral("user:%1:").arg(login())}}}},
                        {kWifiType, {{QStringLiteral("ssid"), point.ssid}, {QStringLiteral("mode"), QStringLiteral("infrastructure")}}}};
    if (!point.key.isEmpty()) {
        QVariantMap key{{QStringLiteral("key-mgmt"), point.key}};
        if (!password.isEmpty())
            key.insert(QStringLiteral("psk"), password);
        settings.insert(kKeys, key);
    }
    m_failed.remove(name);
    m_attempts.insert(name, {});
    show();
    call(kNmPath, kNm, QStringLiteral("AddAndActivateConnection"), {QVariant::fromValue(settings), pathOrNone(m_wifiDevice), pathOrNone(point.path)},
         [this, name](const QDBusMessage &reply) { started(name, reply, true); });
}

void Network::forgetWifi(const QString &name)
{
    m_failed.remove(name);
    m_attempts.remove(name);
    for (auto it = m_saved.cbegin(); it != m_saved.cend(); ++it) {
        if (!it->ssid.isEmpty() && QString::fromUtf8(it->ssid) == name)
            call(it.key(), kSaved, QStringLiteral("Delete"), {});
    }
}

void Network::toggleWired(const QString &path)
{
    const auto it = std::find_if(m_wired.cbegin(), m_wired.cend(), [&](const QVariant &v) { return text(v.toMap(), "path") == path; });
    if (it == m_wired.cend())
        return;
    const QString active = objectPath(m_objects.value(QDBusObjectPath(path)).value(kDevice), "ActiveConnection");
    if (!active.isEmpty()) {
        ended(path, false);
        deactivate(active);
    } else if (it->toMap().value(QStringLiteral("plugged")).toBool() && !m_attempts.contains(path)) {
        // NetworkManager picks which of its connections suits the port.
        activate(path, QString(), path, QString());
    }
}

QString Network::savedFor(const QString &name) const
{
    QString best;
    for (auto it = m_saved.cbegin(); it != m_saved.cend(); ++it) {
        if (it->ssid.isEmpty() || QString::fromUtf8(it->ssid) != name)
            continue;
        if (m_active.contains(it.key()))
            return it.key();
        if (best.isEmpty() || it->used > m_saved.value(best).used)
            best = it.key();
    }
    return best;
}

QString Network::shareText(const QString &name, const QString &kind, const QString &password, bool hidden)
{
    const auto plain = [](const QString &text) {
        QString out;
        for (const QChar c : text) {
            if (QStringLiteral("\\;,:\"").contains(c))
                out += QLatin1Char('\\');
            out += c;
        }
        return out;
    };
    return QStringLiteral("WIFI:T:") + kind + QStringLiteral(";S:") + plain(name) + (password.isEmpty() ? QString() : QStringLiteral(";P:") + plain(password))
        + (hidden ? QStringLiteral(";H:true;;") : QStringLiteral(";;"));
}

void Network::share(const QString &name)
{
    const QString path = savedFor(name);
    if (path.isEmpty() || !m_shared.isEmpty())
        return;
    const Saved saved = m_saved.value(path);
    const auto show = [this, name, saved](const QString &kind, const QString &password) {
        // The picture is made here, and goes to nobody but the window.
        auto barcode = Prison::Barcode::create(Prison::QRCode);
        if (barcode) {
            barcode->setData(shareText(name, kind, password, saved.hidden));
            m_code = barcode->toImage(QSizeF(400, 400));
        }
        m_shared = {{QStringLiteral("name"), name}, {QStringLiteral("password"), password}, {QStringLiteral("plain"), password.isEmpty()}, {QStringLiteral("picture"), ++m_codes}, {QStringLiteral("waiting"), false}};
        Q_EMIT sharedChanged();
    };
    const bool wep = saved.key == QLatin1String("none");
    if (saved.key.isEmpty() || saved.key == QLatin1String("owe")) {
        show(QStringLiteral("nopass"), QString());
        return;
    }
    m_shared = {{QStringLiteral("name"), name}, {QStringLiteral("waiting"), true}};
    Q_EMIT sharedChanged();
    call(path, kSaved, QStringLiteral("GetSecrets"), {kKeys}, [this, show, wep, name](const QDBusMessage &reply) {
        if (m_shared.value(QStringLiteral("name")) != name || !m_shared.value(QStringLiteral("waiting")).toBool()) // closed meanwhile
            return;
        const QVariantMap keys = reply.type() == QDBusMessage::ReplyMessage ? qdbus_cast<NmSettings>(reply.arguments().value(0)).value(kKeys) : QVariantMap();
        const QString password = keys.value(wep ? QStringLiteral("wep-key0") : QStringLiteral("psk")).toString();
        if (password.isEmpty()) {
            endShare();
            Q_EMIT failed(tr("The password of this network can't be read."));
            return;
        }
        show(wep ? QStringLiteral("WEP") : QStringLiteral("WPA"), password);
    });
}

void Network::endShare()
{
    if (m_shared.isEmpty())
        return;
    m_shared.clear();
    m_code = {};
    Q_EMIT sharedChanged();
}
