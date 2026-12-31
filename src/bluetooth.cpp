// SPDX-License-Identifier: MIT
#include "bluetooth.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QRegularExpression>
#include <QTimer>

namespace
{
const QString kBluez = QStringLiteral("org.bluez");
const QString kProps = QStringLiteral("org.freedesktop.DBus.Properties");
const QString kDevice = QStringLiteral("org.bluez.Device1");
const QString kAdapter = QStringLiteral("org.bluez.Adapter1");
const QString kAgentPath = QStringLiteral("/waldrichsettings/BluetoothAgent");
constexpr int kScanMs = 30000;

QDBusPendingCall callAgentManager(const QString &method, const QVariantList &more = {})
{
    auto msg = QDBusMessage::createMethodCall(kBluez, QStringLiteral("/org/bluez"), QStringLiteral("org.bluez.AgentManager1"), method);
    msg << QVariant::fromValue(QDBusObjectPath(kAgentPath));
    for (const QVariant &v : more)
        msg << v;
    return QDBusConnection::systemBus().asyncCall(msg);
}
}

Bluetooth::Bluetooth(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<BluezInterfaces>();
    qDBusRegisterMetaType<BluezObjects>();
    m_scanTimer.setSingleShot(true);
    connect(&m_scanTimer, &QTimer::timeout, this, &Bluetooth::stopScan);
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(250);
    connect(&m_refreshTimer, &QTimer::timeout, this, &Bluetooth::refresh);
}

Bluetooth::~Bluetooth()
{
    watch(false);
}

void Bluetooth::watch(bool on)
{
    if (on == m_watching)
        return;
    if (!on) { // the search takes radio time, and nobody is there to answer
        cancelPairing();
        stopScan();
    }
    m_watching = on;
    auto bus = QDBusConnection::systemBus();
    const auto turn = [&](const QString &path, const QString &interface, const QString &signal, const char *slot) {
        on ? bus.connect(kBluez, path, interface, signal, this, slot) : bus.disconnect(kBluez, path, interface, signal, this, slot);
    };
    // An empty path matches every device.
    turn(QString(), kProps, QStringLiteral("PropertiesChanged"), SLOT(onPropertiesChanged(QString, QVariantMap, QStringList, QDBusMessage)));
    // Devices paired, removed, or their battery interface coming and going.
    for (const auto &signal : {QStringLiteral("InterfacesAdded"), QStringLiteral("InterfacesRemoved")})
        turn(QStringLiteral("/"), QStringLiteral("org.freedesktop.DBus.ObjectManager"), signal, SLOT(onObjectsChanged()));
    if (on)
        refresh();
    else
        m_refreshTimer.stop();
}

void Bluetooth::onObjectsChanged()
{
    // A search turns up many at once: one reading for all of them.
    if (!m_refreshTimer.isActive())
        m_refreshTimer.start();
}

void Bluetooth::refresh()
{
    auto msg = QDBusMessage::createMethodCall(kBluez, QStringLiteral("/"), QStringLiteral("org.freedesktop.DBus.ObjectManager"), QStringLiteral("GetManagedObjects"));
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        const QDBusPendingReply<BluezObjects> reply = *call;
        if (!m_watching)
            return;
        QStringList adapters;
        bool powered = false, discoverable = false;
        QString hostName;
        const BluezObjects objects = reply.isValid() ? reply.value() : BluezObjects();
        for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
            const auto adapter = it.value().constFind(kAdapter);
            if (adapter == it.value().cend())
                continue;
            adapters.append(it.key().path());
            powered = powered || adapter->value(QStringLiteral("Powered")).toBool();
            discoverable = discoverable || adapter->value(QStringLiteral("Discoverable")).toBool();
            if (hostName.isEmpty())
                hostName = adapter->value(QStringLiteral("Alias")).toString();
        }
        if (scanning()) {
            for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
                if (it.value().value(kDevice).contains(QStringLiteral("RSSI")))
                    m_heard.insert(it.key().path());
            }
        }
        m_paired = pairedDevices(objects);
        m_nearby = nearbyDevices(objects, m_heard);
        const bool changed = !std::exchange(m_known, true) || adapters != m_adapters || powered != m_powered || discoverable != m_discoverable || hostName != m_hostName;
        m_adapters = adapters;
        m_powered = powered;
        m_discoverable = discoverable;
        m_hostName = hostName;
        if (changed)
            Q_EMIT pairedChanged();
        if (!powered && scanning())
            stopScan();
        show();
    });
}

void Bluetooth::show()
{
    // New ones go last, so that none moves away from under the pointer.
    QMap<int, QVariant> found;
    for (const QVariant &d : std::as_const(m_nearby)) {
        QVariantMap device = d.toMap();
        const QString path = device.value(QStringLiteral("path")).toString();
        if (!m_order.contains(path))
            m_order.append(path);
        device.insert(QStringLiteral("busy"), m_busy.contains(path));
        device.insert(QStringLiteral("failed"), m_failed.contains(path));
        found.insert(m_order.indexOf(path), device);
    }
    if (found.values() != m_shownNearby) {
        m_shownNearby = found.values();
        Q_EMIT nearbyChanged();
    }
    QVariantList shown;
    for (const QVariant &d : std::as_const(m_paired)) {
        QVariantMap device = d.toMap();
        const QString path = device.value(QStringLiteral("path")).toString();
        // It got in on its own after all.
        if (device.value(QStringLiteral("connected")).toBool())
            m_failed.remove(path);
        device.insert(QStringLiteral("busy"), m_busy.contains(path));
        device.insert(QStringLiteral("failed"), m_failed.contains(path));
        shown.append(device);
    }
    if (shown == m_shown)
        return;
    m_shown = shown;
    Q_EMIT pairedChanged();
}

QVariantList Bluetooth::nearbyDevices(const BluezObjects &objects, const QSet<QString> &heard)
{
    QVariantList found;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QVariantMap device = it.value().value(kDevice);
        if (!heard.contains(it.key().path()) || device.value(QStringLiteral("Paired")).toBool() || device.value(QStringLiteral("Name")).toString().trimmed().isEmpty())
            continue;
        QVariantMap d = describe(device, {}, device.value(QStringLiteral("Connected")).toBool());
        d.insert(QStringLiteral("path"), it.key().path());
        found.append(d);
    }
    return found;
}

void Bluetooth::scan()
{
    if (!m_powered || scanning() || !m_pairing.isEmpty())
        return;
    m_heard.clear();
    m_order.clear();
    m_nearby.clear();
    m_failed.clear();
    m_scanTimer.start(kScanMs);
    show();
    Q_EMIT scanningChanged();
    for (const QString &adapter : std::as_const(m_adapters)) {
        auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(kBluez, adapter, kAdapter, QStringLiteral("StartDiscovery"))), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
            call->deleteLater();
            if (call->isError() && call->error().name() != QLatin1String("org.bluez.Error.InProgress"))
                stopScan();
            // The ones BlueZ already knew aren't announced again.
            refresh();
        });
    }
}

void Bluetooth::stopScan()
{
    // From the timer it is no longer active, but the search still runs.
    const bool timedOut = sender() == &m_scanTimer;
    if (!scanning() && !timedOut)
        return;
    m_scanTimer.stop();
    for (const QString &adapter : std::as_const(m_adapters))
        QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(kBluez, adapter, kAdapter, QStringLiteral("StopDiscovery")));
    Q_EMIT scanningChanged();
}

void Bluetooth::pairDevice(const QString &path)
{
    const bool known = std::any_of(m_nearby.cbegin(), m_nearby.cend(), [&](const QVariant &d) { return d.toMap().value(QStringLiteral("path")).toString() == path; });
    if (!known || !m_pairing.isEmpty() || m_busy.contains(path))
        return;
    // Pairing during a search is slow and often fails.
    stopScan();
    m_pairing = path;
    m_busy.insert(path);
    m_failed.remove(path);
    show();
    if (!m_agent) {
        m_agent = new QObject(this);
        new PairingAgent(m_agent, this);
        QDBusConnection::systemBus().registerObject(kAgentPath, m_agent);
    }
    callAgentManager(QStringLiteral("RegisterAgent"), {QStringLiteral("KeyboardDisplay")});
    // Long enough to find the device's buttons and type a code.
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(kBluez, path, kDevice, QStringLiteral("Pair")), 120000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, path] {
        call->deleteLater();
        const bool cancelled = m_pairing != path;
        if (!cancelled)
            endPairing();
        m_busy.remove(path);
        if (cancelled || (call->isError() && call->error().name() != QLatin1String("org.bluez.Error.AlreadyExists"))) {
            if (!cancelled && call->error().name() != QLatin1String("org.bluez.Error.AuthenticationCanceled"))
                m_failed.insert(path);
            show();
            refresh();
            return;
        }
        auto msg = QDBusMessage::createMethodCall(kBluez, path, kProps, QStringLiteral("Set"));
        msg << kDevice << QStringLiteral("Trusted") << QVariant::fromValue(QDBusVariant(true));
        QDBusConnection::systemBus().asyncCall(msg);
        connectDevice(path);
    });
}

void Bluetooth::cancelPairing()
{
    if (m_pairing.isEmpty())
        return;
    const QString path = m_pairing;
    answer(false);
    endPairing();
    QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(kBluez, path, kDevice, QStringLiteral("CancelPairing")));
}

void Bluetooth::endPairing()
{
    m_pairing.clear();
    callAgentManager(QStringLiteral("UnregisterAgent"));
    ask({}, {});
}

void Bluetooth::ask(const QVariantMap &prompt, const QDBusMessage &request)
{
    m_request = request;
    if (prompt == m_prompt)
        return;
    m_prompt = prompt;
    Q_EMIT promptChanged();
}

void Bluetooth::answer(bool yes, const QString &text)
{
    if (m_request.type() != QDBusMessage::MethodCallMessage)
        return;
    const QString kind = m_prompt.value(QStringLiteral("kind")).toString();
    QDBusMessage reply = m_request.createReply();
    if (!yes) {
        reply = m_request.createErrorReply(QStringLiteral("org.bluez.Error.Rejected"), QStringLiteral("Refused"));
    } else if (kind == QLatin1String("pin")) {
        // BlueZ takes 1 to 16 characters.
        if (text.isEmpty() || text.toUtf8().size() > 16)
            return;
        reply << text;
    } else if (kind == QLatin1String("passkey")) {
        static const QRegularExpression digits(QStringLiteral("^[0-9]{1,6}$"));
        if (!digits.match(text).hasMatch())
            return;
        reply << text.toUInt();
    }
    QDBusConnection::systemBus().send(reply);
    ask({}, {});
}

void Bluetooth::forget(const QString &path)
{
    const bool known = std::any_of(m_paired.cbegin(), m_paired.cend(), [&](const QVariant &d) { return d.toMap().value(QStringLiteral("path")).toString() == path; });
    if (!known)
        return;
    // A device's object sits under its adapter's.
    auto msg = QDBusMessage::createMethodCall(kBluez, path.section(QLatin1Char('/'), 0, -2), kAdapter, QStringLiteral("RemoveDevice"));
    msg << QVariant::fromValue(QDBusObjectPath(path));
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, path] {
        call->deleteLater();
        m_failed.remove(path);
        refresh();
    });
}

bool PairingAgent::ours(const QDBusObjectPath &device, const QDBusMessage &message) const
{
    if (!m_watcher->m_pairing.isEmpty() && device.path() == m_watcher->m_pairing)
        return true;
    message.setDelayedReply(true);
    QDBusConnection::systemBus().send(message.createErrorReply(QStringLiteral("org.bluez.Error.Rejected"), QStringLiteral("Not pairing this device")));
    return false;
}

void PairingAgent::ask(const QString &kind, const QString &code, const QDBusMessage &message)
{
    QString name;
    for (const QVariant &d : std::as_const(m_watcher->m_nearby)) {
        if (d.toMap().value(QStringLiteral("path")).toString() == m_watcher->m_pairing)
            name = d.toMap().value(QStringLiteral("name")).toString();
    }
    // A code to type on the device asks nothing back.
    const bool waits = kind != QLatin1String("show");
    if (waits)
        message.setDelayedReply(true);
    m_watcher->ask({{QStringLiteral("path"), m_watcher->m_pairing}, {QStringLiteral("name"), name}, {QStringLiteral("kind"), kind}, {QStringLiteral("code"), code}},
                   waits ? message : QDBusMessage());
}

void PairingAgent::Release() { m_watcher->ask({}, {}); }
void PairingAgent::Cancel() { m_watcher->ask({}, {}); }

QString PairingAgent::RequestPinCode(const QDBusObjectPath &device, const QDBusMessage &message)
{
    if (ours(device, message))
        ask(QStringLiteral("pin"), {}, message);
    return {};
}

uint PairingAgent::RequestPasskey(const QDBusObjectPath &device, const QDBusMessage &message)
{
    if (ours(device, message))
        ask(QStringLiteral("passkey"), {}, message);
    return 0;
}

void PairingAgent::DisplayPinCode(const QDBusObjectPath &device, const QString &code, const QDBusMessage &message)
{
    if (ours(device, message))
        ask(QStringLiteral("show"), code, message);
}

void PairingAgent::DisplayPasskey(const QDBusObjectPath &device, uint passkey, ushort, const QDBusMessage &message)
{
    if (ours(device, message))
        ask(QStringLiteral("show"), QStringLiteral("%1").arg(passkey, 6, 10, QLatin1Char('0')), message);
}

void PairingAgent::RequestConfirmation(const QDBusObjectPath &device, uint passkey, const QDBusMessage &message)
{
    if (ours(device, message))
        ask(QStringLiteral("confirm"), QStringLiteral("%1").arg(passkey, 6, 10, QLatin1Char('0')), message);
}

// The user asked for this pairing, so there is nothing more to ask.
void PairingAgent::RequestAuthorization(const QDBusObjectPath &device, const QDBusMessage &message) { ours(device, message); }
void PairingAgent::AuthorizeService(const QDBusObjectPath &device, const QString &, const QDBusMessage &message) { ours(device, message); }

QVariantList Bluetooth::pairedDevices(const BluezObjects &objects)
{
    QList<QVariantMap> found;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QVariantMap device = it.value().value(kDevice);
        if (!device.value(QStringLiteral("Paired")).toBool())
            continue;
        QVariantMap d = describe(device, it.value().value(QStringLiteral("org.bluez.Battery1")), device.value(QStringLiteral("Connected")).toBool());
        d.insert(QStringLiteral("path"), it.key().path());
        found.append(d);
    }
    std::sort(found.begin(), found.end(), [](const QVariantMap &a, const QVariantMap &b) {
        const bool first = a.value(QStringLiteral("connected")).toBool();
        if (first != b.value(QStringLiteral("connected")).toBool())
            return first;
        return a.value(QStringLiteral("name")).toString().localeAwareCompare(b.value(QStringLiteral("name")).toString()) < 0;
    });
    return QVariantList(found.cbegin(), found.cend());
}

void Bluetooth::toggle(const QString &path)
{
    bool known = false, connected = false;
    for (const QVariant &d : std::as_const(m_paired)) {
        if (d.toMap().value(QStringLiteral("path")).toString() != path)
            continue;
        known = true;
        connected = d.toMap().value(QStringLiteral("connected")).toBool();
    }
    if (!known || m_busy.contains(path))
        return;
    m_busy.insert(path);
    m_failed.remove(path);
    if (!connected) {
        connectDevice(path);
        return;
    }
    show();
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(kBluez, path, kDevice, QStringLiteral("Disconnect"))), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, path] {
        call->deleteLater();
        m_busy.remove(path);
        show();
        refresh();
    });
}

void Bluetooth::connectDevice(const QString &path)
{
    m_busy.insert(path);
    show();
    // A device that's off or far takes BlueZ longer to give up on than the usual 25 seconds.
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(QDBusMessage::createMethodCall(kBluez, path, kDevice, QStringLiteral("Connect")), 60000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, path] {
        call->deleteLater();
        m_busy.remove(path);
        if (call->isError() && call->error().name() != QLatin1String("org.bluez.Error.AlreadyConnected"))
            m_failed.insert(path);
        show();
        refresh();
    });
}

void Bluetooth::setPowered(bool on) { setAdapters(QStringLiteral("Powered"), on); }
void Bluetooth::setDiscoverable(bool on) { setAdapters(QStringLiteral("Discoverable"), on); }

void Bluetooth::setAdapters(const QString &property, bool on)
{
    for (const QString &adapter : std::as_const(m_adapters)) {
        auto msg = QDBusMessage::createMethodCall(kBluez, adapter, kProps, QStringLiteral("Set"));
        msg << kAdapter << property << QVariant::fromValue(QDBusVariant(on));
        auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(msg), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, on] {
            call->deleteLater();
            if (call->isError())
                Q_EMIT failed(on ? tr("Bluetooth couldn't be changed. A switch or a key on the computer may keep it off.") : tr("Bluetooth couldn't be changed."));
            refresh();
        });
    }
}

void Bluetooth::onPropertiesChanged(const QString &interface, const QVariantMap &changed, const QStringList &, const QDBusMessage &message)
{
    // Strength of signal and the like change all the time, and aren't shown.
    const auto any = [&](std::initializer_list<const char *> keys) {
        return std::any_of(keys.begin(), keys.end(), [&](const char *key) { return changed.contains(QLatin1String(key)); });
    };
    if (interface == QLatin1String("org.bluez.Battery1") || (interface == kAdapter && any({"Powered", "Discoverable", "Alias"}))
        || (interface == kDevice && !any({"Connected"}) && any({"Paired", "Name", "Alias", "Icon"}))) {
        refresh();
        return;
    }
    // One BlueZ remembered from before, now heard by this search.
    if (interface == kDevice && scanning() && changed.contains(QStringLiteral("RSSI")) && !m_heard.contains(message.path())) {
        m_heard.insert(message.path());
        onObjectsChanged();
    }
    if (interface != QLatin1String("org.bluez.Device1") || !changed.contains(QStringLiteral("Connected")))
        return;
    // The list follows connections; the battery arrives a moment later and refreshes again.
    refresh();
    QTimer::singleShot(3000, this, &Bluetooth::refresh);
}

QVariantMap Bluetooth::describe(const QVariantMap &device, const QVariantMap &battery, bool connected)
{
    const QString alias = device.value(QStringLiteral("Alias")).toString();
    return {
        {QStringLiteral("name"), alias.isEmpty() ? device.value(QStringLiteral("Name")).toString() : alias},
        {QStringLiteral("icon"), device.value(QStringLiteral("Icon"), QStringLiteral("bluetooth")).toString()},
        {QStringLiteral("connected"), connected},
        {QStringLiteral("battery"), battery.contains(QStringLiteral("Percentage")) ? battery.value(QStringLiteral("Percentage")).toInt() : -1},
    };
}
