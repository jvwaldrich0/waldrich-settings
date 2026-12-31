// SPDX-License-Identifier: GPL-3.0-or-later
#include "power.h"

#include <KQuickConfigModule>
#include <KQuickConfigModuleLoader>
#include <QAbstractItemModel>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QTimer>
#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;

static const QString Properties = u"org.freedesktop.DBus.Properties"_s, UPower = u"org.freedesktop.UPower"_s, UPowerPath = u"/org/freedesktop/UPower"_s, Device = u"org.freedesktop.UPower.Device"_s;
// power-profiles-daemon since 0.20 and before; tuned has the same with tuned-ppd
static const std::pair<QString, QString> Daemons[] = {{u"org.freedesktop.UPower.PowerProfiles"_s, u"/org/freedesktop/UPower/PowerProfiles"_s}, {u"net.hadess.PowerProfiles"_s, u"/net/hadess/PowerProfiles"_s}};

static QDBusMessage ask(const QString &service, const QString &path, const QString &interface, const QString &method, const QVariantList &with = {})
{
    auto message = QDBusMessage::createMethodCall(service, path, interface, method);
    message.setArguments(with);
    return message;
}

Power::Power(QObject *parent)
    : QObject(parent)
{
}

Power::~Power()
{
    rest();
}

void Power::watch(const KPluginMetaData &data, const std::shared_ptr<QQmlEngine> &engine)
{
    if (m_watching)
        return;
    m_watching = true;
    listen(true);
    readProfile();
    readBatteries();
    if (!data.isValid())
        return;
    m_engine = engine;
    const auto made = KQuickConfigModuleLoader::loadModule(data, this, {}, engine);
    // a Plasma with other names in there gets the link to its own page
    if (!made || !made.plugin->property("settings").value<QObject *>()) {
        if (made)
            delete made.plugin;
        Q_EMIT changed();
        return;
    }
    m_module = made.plugin;
    m_module->load();
    // the module looks for the hardware and for PowerDevil by itself, and says so property by property
    for (const char *name : {"supportsBatteryProfiles", "isLidPresent", "isPowerButtonPresent", "isChargeStopThresholdSupported", "isBatteryConservationModeSupported", "powerManagementServiceRegistered"}) {
        const QMetaProperty property = m_module->metaObject()->property(m_module->metaObject()->indexOfProperty(name));
        if (property.hasNotifySignal())
            connect(m_module, property.notifySignal(), this, metaObject()->method(metaObject()->indexOfSignal("changed()")));
    }
    Q_EMIT changed();
}

void Power::rest()
{
    if (!m_watching)
        return;
    m_watching = false;
    listen(false);
    delete m_module;
    m_engine.reset();
}

// --- the profile

void Power::listen(bool on)
{
    auto bus = QDBusConnection::systemBus();
    const auto turn = [&](const QString &service, const QString &path, const QString &interface, const QString &signal, const char *slot) {
        on ? bus.connect(service, path, interface, signal, this, slot) : bus.disconnect(service, path, interface, signal, this, slot);
    };
    for (const auto &[service, path] : Daemons)
        turn(service, path, Properties, u"PropertiesChanged"_s, SLOT(profileTold(QString,QVariantMap,QStringList)));
    turn(UPower, UPowerPath, UPower, u"DeviceAdded"_s, SLOT(readBatteries()));
    turn(UPower, UPowerPath, UPower, u"DeviceRemoved"_s, SLOT(readBatteries()));
    turn(UPower, {}, Properties, u"PropertiesChanged"_s, SLOT(batteryTold()));
}

void Power::readProfile()
{
    for (const auto &[service, path] : Daemons) {
        auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask(service, path, Properties, u"GetAll"_s, {service}), 5000), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, service = service, path = path] {
            call->deleteLater();
            const QDBusPendingReply<QVariantMap> reply = *call;
            if (reply.isError() || (!m_service.isEmpty() && m_service != service))
                return;
            m_service = service;
            m_path = path;
            profileTold(service, reply.value(), {});
        });
    }
}

void Power::profileTold(const QString &interface, const QVariantMap &what, const QStringList &)
{
    if (interface != m_service)
        return;
    const auto rows = [&](const QString &key) {
        QList<QVariantMap> out;
        const QVariant value = what.value(key);
        if (value.canConvert<QDBusArgument>())
            value.value<QDBusArgument>() >> out;
        return out;
    };
    if (what.contains(u"ActiveProfile"_s))
        m_profile = what[u"ActiveProfile"_s].toString();
    if (what.contains(u"PerformanceDegraded"_s))
        m_degraded = what[u"PerformanceDegraded"_s].toString();
    if (what.contains(u"Profiles"_s)) {
        m_profiles.clear();
        const auto all = rows(u"Profiles"_s);
        for (const QVariantMap &one : all)
            m_profiles << one.value(u"Profile"_s).toString();
    }
    if (what.contains(u"ActiveProfileHolds"_s)) {
        m_holds.clear();
        const auto all = rows(u"ActiveProfileHolds"_s);
        for (const QVariantMap &one : all)
            m_holds << one.value(u"ApplicationId"_s).toString();
        m_holds.removeAll(QString());
    }
    Q_EMIT profileChanged();
}

QVariantList Power::profiles() const
{
    QVariantList out;
    const struct {
        QString id, name, glyph;
    } all[] = {{u"power-saver"_s, tr("Power saver"), u"savings"_s}, {u"balanced"_s, tr("Balanced"), u"tune"_s}, {u"performance"_s, tr("Performance"), u"speed"_s}};
    for (const auto &[id, name, glyph] : all)
        if (m_profiles.contains(id))
            out << QVariantMap{{u"id"_s, id}, {u"name"_s, name}, {u"glyph"_s, glyph}};
    return out;
}

QString Power::profileNote() const
{
    if (m_degraded == "lap-detected"_L1)
        return tr("It is slower now, because the computer lies on somebody's lap.");
    if (m_degraded == "high-operating-temperature"_L1)
        return tr("It is slower now, because the computer is hot.");
    if (!m_degraded.isEmpty())
        return tr("It is slower now than it could be.");
    return m_holds.isEmpty() ? QString() : tr("Held by %1 while it runs.").arg(m_holds.join(u", "_s));
}

void Power::setProfile(const QString &profile)
{
    if (m_service.isEmpty() || profile == m_profile || !m_profiles.contains(profile))
        return;
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask(m_service, m_path, Properties, u"Set"_s, {m_service, u"ActiveProfile"_s, QVariant::fromValue(QDBusVariant(profile))})), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        if (call->isError())
            Q_EMIT failed(tr("The power profile couldn't be changed."));
        readProfile();
    });
}

// --- the batteries

void Power::batteryTold()
{
    if (std::exchange(m_asked, true)) // several say something at once
        return;
    QTimer::singleShot(300, this, [this] {
        m_asked = false;
        if (m_watching)
            readBatteries();
    });
}

void Power::readBatteries()
{
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask(UPower, UPowerPath, UPower, u"EnumerateDevices"_s), 5000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        const QDBusPendingReply<QList<QDBusObjectPath>> reply = *call;
        const auto paths = reply.isError() ? QList<QDBusObjectPath>() : reply.value();
        auto found = std::make_shared<QMap<QString, QVariantMap>>();
        auto left = std::make_shared<qsizetype>(paths.size());
        const auto done = [this, found] {
            QVariantList out;
            for (const QVariantMap &one : std::as_const(*found)) {
                const uint type = one[u"Type"_s].toUInt(), state = one[u"State"_s].toUInt();
                const bool own = one[u"PowerSupply"_s].toBool();
                if (type < 2 || !one[u"IsPresent"_s].toBool()) // mains, and an empty bay
                    continue;
                const auto time = [&](const QString &key) {
                    const qint64 minutes = one[key].toLongLong() / 60;
                    return minutes <= 0 ? QString() : minutes < 60 ? tr("%1 min").arg(minutes) : tr("%1 h %2 min").arg(minutes / 60).arg(minutes % 60);
                };
                const QString empty = time(u"TimeToEmpty"_s), full = time(u"TimeToFull"_s);
                const QString says = state == 1 ? (full.isEmpty() ? tr("Charging") : tr("Charging, full in %1").arg(full)) : state == 4 ? tr("Full") : state == 5 ? tr("Plugged in, not charging")
                    : state == 2 && own                                                                                              ? (empty.isEmpty() ? tr("In use") : tr("%1 left").arg(empty))
                                                                                                                                     : QString();
                const QString glyph = own ? u"battery-charging-full"_s : type == 5 ? u"mouse"_s : type == 6 ? u"keyboard"_s : type == 8 ? u"smartphone"_s : u"battery-charging-full"_s;
                const double health = one[u"Capacity"_s].toDouble();
                out << QVariantMap{{u"name"_s, own ? tr("Battery") : one[u"Model"_s].toString()}, {u"own"_s, own}, {u"glyph"_s, glyph}, {u"percent"_s, qRound(one[u"Percentage"_s].toDouble())}, {u"state"_s, says},
                    // a new battery can hold more than it should, and 0 is what UPower says when it doesn't know
                    {u"health"_s, own && health > 0 ? qMin(100, qRound(health)) : -1}, {u"cycles"_s, own ? qMax(-1, one.value(u"ChargeCycles"_s, -1).toInt()) : -1}};
            }
            std::ranges::stable_partition(out, [](const QVariant &one) { return one.toMap()[u"own"_s].toBool(); });
            if (out == m_batteries)
                return;
            m_batteries = out;
            Q_EMIT batteriesChanged();
        };
        if (paths.isEmpty())
            done();
        for (const QDBusObjectPath &path : paths) {
            auto *one = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(ask(UPower, path.path(), Properties, u"GetAll"_s, {Device}), 5000), this);
            connect(one, &QDBusPendingCallWatcher::finished, this, [one, found, left, done, path] {
                one->deleteLater();
                if (const QDBusPendingReply<QVariantMap> about = *one; !about.isError())
                    found->insert(path.path(), about.value());
                if (--*left == 0)
                    done();
            });
        }
    });
}

// --- what PowerDevil does

bool Power::is(const char *property) const
{
    return m_module && m_module->property(property).toBool();
}

QString Power::problem() const
{
    if (!m_module || is("powerManagementServiceRegistered"))
        return {};
    const QString reason = m_module->property("powerManagementServiceErrorReason").toString();
    return reason.isEmpty() ? tr("The power service of Plasma isn't running.") : reason;
}

QVariantList Power::supplies() const
{
    if (!m_module)
        return {};
    if (!is("supportsBatteryProfiles"))
        return {QVariantMap{{u"id"_s, u"AC"_s}, {u"name"_s, QString()}}};
    return {QVariantMap{{u"id"_s, u"AC"_s}, {u"name"_s, tr("Plugged in")}}, QVariantMap{{u"id"_s, u"Battery"_s}, {u"name"_s, tr("On battery")}}};
}

QObject *Power::supply(const QString &id) const
{
    const auto *all = m_module ? m_module->property("settings").value<QObject *>() : nullptr;
    return all ? all->property(id == "AC"_L1 ? "profileAC" : "profileBattery").value<QObject *>() : nullptr;
}

QObject *Power::outside() const
{
    return m_module ? m_module->property("externalServiceSettings").value<QObject *>() : nullptr;
}

QVariantMap Power::settings(const QString &id) const
{
    const QObject *from = supply(id);
    if (!from)
        return {};
    const auto when = [&](const char *on, const char *seconds) { return from->property(on).toUInt() ? from->property(seconds).toInt() : 0; };
    return {{u"dim"_s, when("dimDisplayWhenIdle", "dimDisplayIdleTimeoutSec")}, {u"off"_s, when("turnOffDisplayWhenIdle", "turnOffDisplayIdleTimeoutSec")}, {u"sleep"_s, when("autoSuspendAction", "autoSuspendIdleTimeoutSec")},
        {u"sleepAction"_s, from->property("autoSuspendAction").toInt()}, {u"lid"_s, from->property("lidAction").toInt()}, {u"button"_s, from->property("powerButtonAction").toInt()}};
}

QVariantList Power::choices(const QString &what) const
{
    QVariantList out;
    const char *name = what == "lid"_L1 ? "lidActionModel" : what == "button"_L1 ? "powerButtonActionModel" : "autoSuspendActionModel";
    const auto *model = m_module ? qobject_cast<QAbstractItemModel *>(m_module->property(name).value<QObject *>()) : nullptr;
    if (!model)
        return out;
    const int value = model->roleNames().key("value", -1);
    for (int i = 0; i < model->rowCount(); ++i) {
        const QModelIndex at = model->index(i, 0);
        out << QVariantMap{{u"value"_s, at.data(value).toInt()}, {u"name"_s, at.data(Qt::DisplayRole).toString()}};
    }
    return out;
}

void Power::set(const QString &id, const QString &what, int value)
{
    QObject *to = supply(id);
    if (!to || m_busy)
        return;
    const auto when = [&](const char *on, const char *seconds) {
        to->setProperty(on, value > 0);
        if (value > 0)
            to->setProperty(seconds, value);
    };
    if (what == "dim"_L1)
        when("dimDisplayWhenIdle", "dimDisplayIdleTimeoutSec");
    else if (what == "off"_L1)
        when("turnOffDisplayWhenIdle", "turnOffDisplayIdleTimeoutSec");
    else if (what == "sleep"_L1) {
        if (value <= 0)
            to->setProperty("autoSuspendAction", 0U);
        else {
            if (!to->property("autoSuspendAction").toUInt()) // hibernating or shutting down stays, when that was chosen
                to->setProperty("autoSuspendAction", 1U);
            to->setProperty("autoSuspendIdleTimeoutSec", value);
        }
    } else if (what == "lid"_L1)
        to->setProperty("lidAction", uint(value));
    else if (what == "button"_L1)
        to->setProperty("powerButtonAction", uint(value));
    else
        return;
    save();
}

// PowerDevil is told by the module. For the charge limit it asks for the password, and the window goes on meanwhile.
void Power::save()
{
    m_busy = true;
    Q_EMIT changed();
    const QPointer<Power> here(this);
    m_module->save();
    if (!here)
        return;
    m_busy = false;
    Q_EMIT changed();
}

int Power::chargeLimit() const
{
    return is("isChargeStopThresholdSupported") && outside() ? outside()->property("chargeStopThreshold").toInt() : -1;
}

bool Power::conserves() const
{
    return outside() && outside()->property("batteryConservationMode").toInt() > 0;
}

void Power::setChargeLimit(int percent)
{
    if (chargeLimit() < 0 || percent == chargeLimit() || m_busy)
        return;
    outside()->setProperty("chargeStopThreshold", qBound(50, percent, 100));
    // it starts to charge below this one, which can't be above the other
    if (is("isChargeStartThresholdSupported") && outside()->property("chargeStartThreshold").toInt() >= percent)
        outside()->setProperty("chargeStartThreshold", percent - 5);
    save();
    if (!m_module)
        return;
    m_module->load(); // what the hardware says now
    if (chargeLimit() != percent)
        Q_EMIT failed(tr("The charge limit couldn't be changed."));
    Q_EMIT changed();
}

void Power::setConserves(bool on)
{
    if (!canConserve() || on == conserves() || m_busy)
        return;
    outside()->setProperty("batteryConservationMode", int(on));
    save();
    if (!m_module)
        return;
    m_module->load();
    if (conserves() != on)
        Q_EMIT failed(tr("The charge limit couldn't be changed."));
    Q_EMIT changed();
}
