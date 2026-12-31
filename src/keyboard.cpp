// SPDX-License-Identifier: GPL-3.0-or-later
#include "keyboard.h"
#include "launch.h"

#include <KConfigGroup>
#include <KDesktopFile>
#include <KLocalizedString>
#include <KWindowSystem>
#include <QCollator>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QFile>
#include <QHash>
#include <QSet>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <algorithm>

using namespace Qt::StringLiterals;

Keyboard::Keyboard(QObject *parent)
    : QObject(parent)
    , m_layout(KSharedConfig::openConfig(u"kxkbrc"_s, KConfig::NoGlobals))
    , m_input(KSharedConfig::openConfig(u"kcminputrc"_s, KConfig::NoGlobals))
    , m_kwin(KSharedConfig::openConfig(u"kwinrc"_s, KConfig::NoGlobals))
{
}

void Keyboard::watch(bool on)
{
    m_watchers.clear();
    if (!on)
        return;
    for (const auto &config : {m_layout, m_input, m_kwin}) {
        config->reparseConfiguration();
        m_watchers << KConfigWatcher::create(config);
        connect(m_watchers.last().data(), &KConfigWatcher::configChanged, this, &Keyboard::changed);
    }
    findMethod();
    askSystem();
    Q_EMIT changed();
}

// --- layouts

// As the list of the X keyboard rules has them, in the language of the desktop
const QHash<QString, QString> &Keyboard::names()
{
    static const QHash<QString, QString> all = [] {
        QHash<QString, QString> out;
        QFile file(QStandardPaths::locate(QStandardPaths::GenericDataLocation, u"X11/xkb/rules/evdev.xml"_s));
        if (!file.open(QIODevice::ReadOnly))
            return out;
        QXmlStreamReader xml(&file);
        QString layout, name;
        bool inside = false, variant = false;
        while (!xml.atEnd()) {
            const auto token = xml.readNext();
            const auto tag = xml.name();
            if (token == QXmlStreamReader::StartElement) {
                if (tag == "layoutList"_L1)
                    inside = true;
                else if (!inside)
                    continue;
                else if (tag == "layout"_L1) {
                    layout.clear();
                    variant = false;
                } else if (tag == "variant"_L1)
                    variant = true;
                else if (tag == "name"_L1) {
                    name = xml.readElementText();
                    if (!variant)
                        layout = name;
                } else if (tag == "description"_L1) {
                    const QString text = xml.readElementText();
                    out.insert(variant ? layout + u':' + name : layout, i18nd("xkeyboard-config", text.toUtf8().constData()));
                }
            } else if (token == QXmlStreamReader::EndElement) {
                if (tag == "layoutList"_L1)
                    break;
                if (tag == "variantList"_L1)
                    variant = false;
            }
        }
        return out;
    }();
    return all;
}

QVariantList Keyboard::all() const
{
    QVariantList out;
    const auto have = ids();
    for (auto it = names().cbegin(); it != names().cend(); ++it)
        if (!have.contains(it.key()) && it.key() != "custom"_L1)
            out << QVariantMap{{u"id"_s, it.key()}, {u"name"_s, it.value()}};
    const QCollator order;
    std::ranges::sort(out, [&](const QVariant &a, const QVariant &b) { return order.compare(a.toMap()[u"name"_s].toString(), b.toMap()[u"name"_s].toString()) < 0; });
    return out;
}

QStringList Keyboard::ids() const
{
    const KConfigGroup group = m_layout->group(u"Layout"_s);
    if (!group.readEntry("Use", false))
        return {};
    const QStringList layouts = group.readEntry("LayoutList", QStringList()), variants = group.readEntry("VariantList", QStringList());
    QStringList out;
    for (qsizetype i = 0; i < layouts.size(); ++i)
        if (!layouts[i].isEmpty())
            out << layouts[i] + (variants.value(i).isEmpty() ? QString() : u':' + variants[i]);
    return out;
}

QVariantList Keyboard::layouts() const
{
    QVariantList out;
    const QStringList all = ids();
    for (const QString &id : all)
        out << QVariantMap{{u"id"_s, id}, {u"name"_s, names().value(id, id)}};
    return out;
}

void Keyboard::setIds(const QStringList &all)
{
    KConfigGroup group = m_layout->group(u"Layout"_s);
    // a name on the panel and a shortcut that somebody gave a layout go along with it
    const QStringList before = ids(), labels = group.readEntry("DisplayNames", QStringList());
    QStringList layouts, variants, names;
    for (const QString &id : all) {
        layouts << id.section(u':', 0, 0);
        variants << id.section(u':', 1);
        names << labels.value(before.indexOf(id));
    }
    group.writeEntry("Use", !all.isEmpty(), KConfig::Notify);
    // as plain text: KConfig writes a list of one empty text as "\\0", and KWin takes that for the name of a variant
    group.writeEntry("LayoutList", layouts.join(u','), KConfig::Notify);
    group.writeEntry("VariantList", variants.join(u','), KConfig::Notify);
    if (names.join(QString()).isEmpty())
        group.writeEntry("DisplayNames", QString(), KConfig::Notify);
    else
        group.writeEntry("DisplayNames", names, KConfig::Notify);
    group.sync();
    tell();
    if (all.isEmpty())
        askSystem();
    Q_EMIT changed();
}

void Keyboard::add(const QString &id)
{
    QStringList all = ids();
    if (all.size() >= 4 || all.contains(id) || !names().contains(id))
        return;
    setIds(all << id);
}

void Keyboard::remove(const QString &id)
{
    QStringList all = ids();
    if (all.removeAll(id))
        setIds(all);
}

void Keyboard::move(const QString &id, int by)
{
    QStringList all = ids();
    const qsizetype from = all.indexOf(id), to = from + by;
    if (from < 0 || to < 0 || to >= all.size())
        return;
    all.move(from, to);
    setIds(all);
}

void Keyboard::tell() const
{
    QDBusConnection::sessionBus().send(QDBusMessage::createSignal(u"/Layouts"_s, u"org.kde.keyboard"_s, u"reloadConfig"_s));
}

void Keyboard::askSystem()
{
    if (!ids().isEmpty())
        return;
    auto message = QDBusMessage::createMethodCall(u"org.kde.keyboard"_s, u"/Layouts"_s, u"org.kde.KeyboardLayouts"_s, u"getLayoutsList"_s);
    message.setAutoStartService(false);
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        QStringList found;
        const QVariant answer = call->reply().arguments().value(0);
        if (call->reply().type() == QDBusMessage::ReplyMessage && answer.canConvert<QDBusArgument>()) {
            const auto list = answer.value<QDBusArgument>();
            list.beginArray();
            while (!list.atEnd()) {
                QString brief, label, name;
                list.beginStructure();
                list >> brief >> label >> name;
                list.endStructure();
                found << name;
            }
            list.endArray();
        }
        m_systems = found.join(u", "_s);
        Q_EMIT changed();
    });
}

QVariantList Keyboard::switches() const
{
    const struct {
        QString value, name;
    } all[] = {{QString(), tr("Only Plasma's shortcut")}, {u"grp:alt_shift_toggle"_s, tr("Alt+Shift")}, {u"grp:ctrl_shift_toggle"_s, tr("Ctrl+Shift")}, {u"grp:win_space_toggle"_s, tr("Meta+Space")},
        {u"grp:caps_toggle"_s, tr("Caps Lock")}, {u"grp:toggle"_s, tr("The right Alt")}, {u"grp:rctrl_toggle"_s, tr("The right Ctrl")}};
    QVariantList out;
    for (const auto &[value, name] : all)
        out << QVariantMap{{u"value"_s, value}, {u"name"_s, name}};
    return out;
}

QString Keyboard::switchKey() const
{
    const KConfigGroup group = m_layout->group(u"Layout"_s);
    const QStringList options = group.readEntry("ResetOldOptions", false) ? group.readEntry("Options", QStringList()) : QStringList();
    const auto at = std::ranges::find_if(options, [](const QString &one) { return one.startsWith("grp:"_L1); });
    return at == options.end() ? QString() : *at;
}

void Keyboard::setSwitchKey(const QString &option)
{
    KConfigGroup group = m_layout->group(u"Layout"_s);
    QStringList options = group.readEntry("ResetOldOptions", false) ? group.readEntry("Options", QStringList()) : QStringList();
    options.removeIf([](const QString &one) { return one.startsWith("grp:"_L1); }); // the others are of somebody who knows them
    if (!option.isEmpty())
        options << option;
    group.writeEntry("Options", options, KConfig::Notify);
    group.writeEntry("ResetOldOptions", !options.isEmpty(), KConfig::Notify);
    group.sync();
    tell();
    Q_EMIT changed();
}

// --- repeating, Num Lock

bool Keyboard::repeats() const { return m_input->group(u"Keyboard"_s).readEntry("KeyRepeat", u"repeat"_s) != "nothing"_L1; }
int Keyboard::delay() const { return qBound(100, m_input->group(u"Keyboard"_s).readEntry("RepeatDelay", 600), 5000); }
int Keyboard::rate() const { return qBound(1, qRound(m_input->group(u"Keyboard"_s).readEntry("RepeatRate", 25.0)), 100); }
int Keyboard::numLock() const { return qBound(0, m_input->group(u"Keyboard"_s).readEntry("NumLock", 2), 2); }

template<class T>
static void keep(const KSharedConfig::Ptr &config, const char *key, const T &value)
{
    KConfigGroup group = config->group(u"Keyboard"_s);
    group.writeEntry(key, value, KConfig::Notify);
    group.sync();
}

void Keyboard::setRepeats(bool on)
{
    keep(m_input, "KeyRepeat", on ? u"repeat"_s : u"nothing"_s);
    Q_EMIT changed();
}

void Keyboard::setDelay(int ms)
{
    keep(m_input, "RepeatDelay", qBound(100, ms, 5000));
    Q_EMIT changed();
}

void Keyboard::setRate(int perSecond)
{
    keep(m_input, "RepeatRate", double(qBound(1, perSecond, 100)));
    Q_EMIT changed();
}

void Keyboard::setNumLock(int state)
{
    keep(m_input, "NumLock", qBound(0, state, 2));
    Q_EMIT changed();
}

// --- input methods

// On Wayland KWin starts the one that kwinrc names, by its desktop file. On X11 it is the business of the session.
void Keyboard::findMethod()
{
    const struct {
        QString name, program, tool;
        QStringList files;
    } all[] = {{u"Fcitx 5"_s, u"fcitx5"_s, u"fcitx5-configtool"_s, {u"fcitx5-wayland-launcher.desktop"_s, u"org.fcitx.Fcitx5.desktop"_s}},
        {u"IBus"_s, u"ibus"_s, u"ibus-setup"_s, {u"org.freedesktop.IBus.Panel.Wayland.Gtk3.desktop"_s, u"org.freedesktop.IBus.Panel.Extension.Gtk3.desktop"_s}}};
    m_method.clear();
    m_methodFile.clear();
    m_methodTool.clear();
    for (const auto &[name, program, tool, files] : all) {
        if (Launch::find(program).isEmpty())
            continue;
        m_method = name;
        m_methodTool = Launch::find(tool);
        if (!KWindowSystem::isPlatformX11() || qEnvironmentVariableIsSet("WAYLAND_DISPLAY"))
            for (const QString &file : files)
                if (const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, file); m_methodFile.isEmpty() && !path.isEmpty() && KDesktopFile(path).desktopGroup().readEntry("X-KDE-Wayland-VirtualKeyboard", false))
                    m_methodFile = path;
        return;
    }
}

bool Keyboard::usesMethod() const
{
    return canUseMethod() && m_kwin->group(u"Wayland"_s).readPathEntry("InputMethod", QString()) == m_methodFile;
}

void Keyboard::setUsesMethod(bool on)
{
    if (!canUseMethod() || on == usesMethod())
        return;
    KConfigGroup group = m_kwin->group(u"Wayland"_s);
    group.writePathEntry("InputMethod", on ? m_methodFile : QString(), KConfig::Notify);
    group.sync();
    Q_EMIT changed();
}

void Keyboard::configureMethod()
{
    if (canConfigureMethod())
        Launch::start(nullptr, m_methodTool, {});
}
