// SPDX-License-Identifier: GPL-3.0-or-later
#include "pointers.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QGuiApplication>
#include <QKeySequence>
#include <QScreen>
#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;

QString Pointers::service = u"org.kde.KWin"_s;

static const QString Root = u"/org/kde/KWin/InputDevice"_s, Device = u"org.kde.KWin.InputDevice"_s, Manager = u"org.kde.KWin.InputDeviceManager"_s, Properties = u"org.freedesktop.DBus.Properties"_s;

static QDBusPendingCall ask(const QString &path, const QString &method, const QVariantList &with)
{
    auto message = QDBusMessage::createMethodCall(Pointers::service, path, Properties, method);
    message.setArguments(with);
    message.setAutoStartService(false);
    return QDBusConnection::sessionBus().asyncCall(message, 5000);
}

// (dddd) and (dd) come as they are on the bus
static QVariant plain(const QVariant &value)
{
    if (!value.canConvert<QDBusArgument>())
        return value;
    const auto argument = value.value<QDBusArgument>();
    if (argument.currentSignature() == "(dddd)"_L1) {
        qreal x, y, w, h;
        argument.beginStructure();
        argument >> x >> y >> w >> h;
        argument.endStructure();
        return QRectF(x, y, w, h);
    }
    if (argument.currentSignature() == "(dd)"_L1) {
        qreal w, h;
        argument.beginStructure();
        argument >> w >> h;
        argument.endStructure();
        return QSizeF(w, h);
    }
    return {};
}

Pointers::Pointers(QObject *parent)
    : QObject(parent)
{
    m_soon.setSingleShot(true);
    m_soon.setInterval(150);
    connect(&m_soon, &QTimer::timeout, this, &Pointers::refresh);
    for (const QString &signal : {u"deviceAdded"_s, u"deviceRemoved"_s})
        QDBusConnection::sessionBus().connect(service, Root, Manager, signal, &m_soon, SLOT(start()));
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &Pointers::changed);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Pointers::changed);
}

void Pointers::refresh()
{
    auto *call = new QDBusPendingCallWatcher(ask(Root, u"Get"_s, {Manager, u"devicesSysNames"_s}), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        const QDBusPendingReply<QDBusVariant> reply = *call;
        m_available = !reply.isError();
        read(reply.isError() ? QStringList() : reply.value().variant().toStringList());
    });
}

void Pointers::read(const QStringList &names)
{
    auto found = std::make_shared<QMap<qsizetype, QVariantMap>>();
    auto left = std::make_shared<qsizetype>(names.size());
    const auto done = [this, found] {
        m_devices = found->values();
        m_known = true;
        Q_EMIT changed();
    };
    if (names.isEmpty())
        done();
    for (qsizetype i = 0; i < names.size(); ++i) {
        auto *call = new QDBusPendingCallWatcher(ask(Root + u'/' + names[i], u"GetAll"_s, {Device}), this);
        connect(call, &QDBusPendingCallWatcher::finished, this, [call, found, left, done, i] {
            call->deleteLater();
            if (const QDBusPendingReply<QVariantMap> reply = *call; !reply.isError()) {
                QVariantMap device = reply.value();
                for (QVariant &value : device)
                    value = plain(value);
                found->insert(i, device);
            }
            if (--*left == 0)
                done();
        });
    }
}

QVariantList Pointers::mice() const
{
    QVariantList out;
    for (const QVariantMap &one : m_devices)
        if (one[u"pointer"_s].toBool() && !one[u"touchpad"_s].toBool() && !one[u"isVirtual"_s].toBool())
            out << one;
    return out;
}

QVariantList Pointers::touchpads() const
{
    QVariantList out;
    for (const QVariantMap &one : m_devices)
        if (one[u"touchpad"_s].toBool())
            out << one;
    return out;
}

QVariantList Pointers::tablets() const
{
    QVariantList out;
    for (const QVariantMap &pen : m_devices) {
        if (!pen[u"tabletTool"_s].toBool())
            continue;
        QVariantMap pad;
        for (const QVariantMap &one : m_devices)
            if (one[u"tabletPad"_s].toBool() && one[u"deviceGroupId"_s] == pen[u"deviceGroupId"_s])
                pad = one;
        QString name = pen[u"name"_s].toString();
        for (const QString &end : {u" Pen"_s, u" Stylus"_s})
            if (name.endsWith(end))
                name.chop(end.size());
        out << QVariantMap{{u"name"_s, name}, {u"pen"_s, pen}, {u"pad"_s, pad}};
    }
    return out;
}

QStringList Pointers::screens() const
{
    QStringList out;
    const auto all = QGuiApplication::screens();
    for (const QScreen *one : all)
        out << one->name();
    return out;
}

void Pointers::set(const QString &name, const QString &property, const QVariant &value)
{
    const auto at = std::ranges::find_if(m_devices, [&](const QVariantMap &one) { return one[u"sysName"_s] == name; });
    if (at == m_devices.end() || !at->contains(property))
        return;
    // at once on the page, or a slider would jump back; what KWin says comes after
    QVariant typed = value;
    typed.convert(at->value(property).metaType());
    at->insert(property, typed);
    auto *call = new QDBusPendingCallWatcher(ask(Root + u'/' + name, u"Set"_s, {Device, property, QVariant::fromValue(QDBusVariant(typed))}), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        if (call->isError())
            Q_EMIT failed(tr("KWin didn't take the change."));
        m_soon.start();
    });
    Q_EMIT changed();
}

void Pointers::setArea(const QString &name, qreal x, qreal y, qreal width, qreal height)
{
    const auto at = std::ranges::find_if(m_devices, [&](const QVariantMap &one) { return one[u"sysName"_s] == name; });
    if (at == m_devices.end() || !at->value(u"supportsInputArea"_s).toBool())
        return;
    const qreal w = qBound(0.1, width, 1.0), h = qBound(0.1, height, 1.0);
    const QRectF area(qBound(0.0, x, 1 - w), qBound(0.0, y, 1 - h), w, h);
    at->insert(u"inputArea"_s, area);
    QDBusArgument argument;
    argument.beginStructure();
    argument << area.x() << area.y() << area.width() << area.height();
    argument.endStructure();
    ask(Root + u'/' + name, u"Set"_s, {Device, u"inputArea"_s, QVariant::fromValue(QDBusVariant(QVariant::fromValue(argument)))});
    Q_EMIT changed();
}

void Pointers::setScreen(const QString &name, const QString &screen)
{
    set(name, u"mapToWorkspace"_s, screen == "*"_L1);
    if (screen != "*"_L1)
        set(name, u"outputName"_s, screen);
}

// --- buttons: KWin reads them from kcminputrc

static KConfigGroup buttons(bool pen, const QString &tablet)
{
    return KSharedConfig::openConfig(u"kcminputrc"_s, KConfig::NoGlobals)->group(u"ButtonRebinds"_s).group(pen ? u"TabletTool"_s : u"Tablet"_s).group(tablet);
}

QString Pointers::button(bool pen, const QString &tablet, int number) const
{
    const QStringList what = buttons(pen, tablet).readEntry(QString::number(number), QStringList());
    const QString kind = what.value(0);
    if (kind.isEmpty() || kind == "ApplicationDefined"_L1)
        return {};
    return kind == "Key"_L1 ? QStringList(what.sliced(1)).join(u',') : what.join(u' '); // "Disabled", or something of the module of Plasma
}

void Pointers::setButton(bool pen, const QString &tablet, int number, const QString &action)
{
    KConfigGroup group = buttons(pen, tablet);
    const QString key = QString::number(number);
    if (action.isEmpty())
        group.deleteEntry(key, KConfig::Notify);
    else if (action == "Disabled"_L1)
        group.writeEntry(key, QStringList{action}, KConfig::Notify);
    else if (const QKeySequence keys = QKeySequence::fromString(action, QKeySequence::PortableText); !keys.isEmpty())
        group.writeEntry(key, QStringList{u"Key"_s, keys.toString(QKeySequence::PortableText)}, KConfig::Notify);
    group.sync();
    Q_EMIT changed();
}
