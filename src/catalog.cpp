// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalog.h"

#include <KAuthorized>
#include <KConfigGroup>
#include <KDesktopFile>
#include <KJsonUtils>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

const QString Catalog::Quick = u"quick"_s, Catalog::Displays = u"displays"_s, Catalog::Power = u"power"_s, Catalog::Other = u"other"_s;

namespace
{
// the languages that are always searched, whatever the desktop speaks
constexpr QLatin1StringView Languages[] = {""_L1, "[pt]"_L1, "[pt_BR]"_L1, "[es]"_L1};

QStringList list(const QJsonValue &value)
{
    if (value.isArray())
        return value.toVariant().toStringList();
    return value.toString().split(u',', Qt::SkipEmptyParts);
}

void add(QStringList &to, const QString &one)
{
    const QString word = Catalog::fold(one);
    if (!word.isEmpty() && !to.contains(word))
        to << word;
}

// at the beginning of a word
bool begins(const QString &text, const QString &word)
{
    for (qsizetype at = text.indexOf(word); at >= 0; at = text.indexOf(word, at + 1))
        if (at == 0 || !text[at - 1].isLetterOrNumber())
            return true;
    return false;
}
}

QString Catalog::fold(const QString &text)
{
    QString out;
    const QString parts = text.normalized(QString::NormalizationForm_D);
    out.reserve(parts.size());
    for (const QChar c : parts)
        if (!c.isMark())
            out += c == u'-' || c == u'‑' ? u' ' : c.toLower(); // Wi-Fi, wi fi
    return out.simplified();
}

QString Catalog::platform()
{
    const QString type = qEnvironmentVariable("XDG_SESSION_TYPE");
    if (type == "x11"_L1)
        return u"xcb"_s;
    return type == "wayland"_L1 || qEnvironmentVariableIsSet("WAYLAND_DISPLAY") || !qEnvironmentVariableIsSet("DISPLAY") ? u"wayland"_s : u"xcb"_s;
}

Catalog::Catalog(const QString &platform)
{
    Page quick{.id = Quick, .name = tr("Quick"), .about = tr("Light and dark, accent color, wallpaper, bar and dock"), .icon = u"lu.waldrich.Settings"_s, .group = {}, .weight = 0};
    // in front, for every day; the modules with everything stay in their group
    const Page displays{.id = Displays, .name = tr("Displays"), .about = tr("Arrange the screens, resolution, scale, rotation, night light"), .icon = u"preferences-desktop-display-randr"_s, .group = {}, .weight = 0};
    const Page power{.id = Power, .name = tr("Power"), .about = tr("Power profile, screen off, sleep, lid, battery"), .icon = u"preferences-system-power-management"_s, .group = {}, .weight = 0};
    m_pages << quick << displays << power;
    readGroups();
    readModules(platform);
    for (Page &page : m_pages) {
        add(page.names, page.name);
        const QStringList more = otherWords().value(page.id);
        for (const QString &word : more) {
            add(page.words, word);
            add(page.common, word);
        }
        page.text = fold(page.text + u' ' + page.about + u' ' + (group(page.group) ? group(page.group)->name : QString()));
    }
}

void Catalog::readGroups()
{
    QSet<QString> seen;
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"systemsettings/categories"_s, QStandardPaths::LocateDirectory);
    for (const QString &folder : folders) {
        const QDir dir(folder);
        const QStringList files = dir.entryList({u"*.desktop"_s}, QDir::Files);
        for (const QString &name : files) {
            const KDesktopFile file(dir.filePath(name));
            const KConfigGroup entry = file.desktopGroup();
            const QString id = entry.readEntry("X-KDE-System-Settings-Category");
            if (id.isEmpty() || seen.contains(id))
                continue;
            seen << id;
            m_groups << Group{id, file.readName(), file.readIcon(), entry.readEntry("X-KDE-System-Settings-Parent-Category"), entry.readEntry("X-KDE-Weight", 100.0)};
        }
    }
    // what has no group, or one that isn't there, still has to be found
    m_groups << Group{Other, tr("Other"), u"preferences-other"_s, {}, 1000};
    std::ranges::stable_sort(m_groups, {}, &Group::weight);
}

void Catalog::readModules(const QString &platform)
{
    const QStringList form = qEnvironmentVariable("PLASMA_PLATFORM").split(u':', Qt::SkipEmptyParts);
    const auto here = [&](const KPluginMetaData &data) {
        const QStringList platforms = list(data.rawData().value("X-KDE-OnlyShowOnQtPlatforms"_L1)), forms = data.formFactors();
        if (!platforms.isEmpty() && !platforms.contains(platform))
            return false;
        // those of the telephone aren't for a computer
        return forms.isEmpty() || (form.isEmpty() ? forms.contains("desktop"_L1) : std::ranges::any_of(form, [&](const QString &one) { return forms.contains(one); }));
    };
    QSet<QString> seen{u"kcm_landingpage"_s}; // the first page of System Settings: here that is Quick
    for (const QString &folder : {u"plasma/kcms"_s, u"plasma/kcms/systemsettings"_s, u"plasma/kcms/systemsettings_qwidgets"_s}) {
        const QList<KPluginMetaData> all = KPluginMetaData::findPlugins(folder, here);
        for (const KPluginMetaData &data : all) {
            const QString id = data.pluginId();
            // what the administrator has forbidden
            if (seen.contains(id) || !KAuthorized::authorizeControlModule(id) || !KAuthorized::authorizeControlModule(id + ".desktop"_L1))
                continue;
            seen << id;
            const QJsonObject raw = data.rawData(), plugin = raw.value("KPlugin"_L1).toObject();
            Page page{.id = id, .name = data.name(), .about = data.description(), .icon = data.iconName(), .group = raw.value("X-KDE-System-Settings-Parent-Category"_L1).toString(),
                .weight = raw.value("X-KDE-Weight"_L1).toVariant().toDouble(), .module = data, .asks = raw.value("X-KDE-System-Settings-Uses-ModuleData"_L1).toBool()};
            if (!raw.contains("X-KDE-Weight"_L1))
                page.weight = 100;
            if (!group(page.group))
                page.group = Other;
            const QStringList local = KJsonUtils::readTranslatedString(raw, u"X-KDE-Keywords"_s).split(u',', Qt::SkipEmptyParts);
            for (const QString &word : local)
                add(page.words, word);
            for (const QLatin1StringView language : Languages) {
                add(page.names, plugin.value("Name"_L1 + language).toString());
                const QStringList words = list(raw.value("X-KDE-Keywords"_L1 + language));
                for (const QString &word : words)
                    add(page.words, word);
                page.text += plugin.value("Description"_L1 + language).toString() + u' ';
            }
            m_pages << page;
        }
    }
    const auto ours = std::ranges::find_if(m_pages, [](const Page &page) { return page.module.isValid(); });
    std::stable_sort(ours, m_pages.end(), [](const Page &a, const Page &b) { return a.weight != b.weight ? a.weight < b.weight : a.name.localeAwareCompare(b.name) < 0; });
}

const Page *Catalog::page(const QString &id) const
{
    const auto at = std::ranges::find(m_pages, id, &Page::id);
    return at == m_pages.end() ? nullptr : &*at;
}

const Group *Catalog::group(const QString &id) const
{
    const auto at = std::ranges::find(m_groups, id, &Group::id);
    return id.isEmpty() || at == m_groups.end() ? nullptr : &*at;
}

QString Catalog::root(const QString &id) const
{
    const Group *one = group(id);
    for (int i = 0; one && i < 8; ++i) { // a circle in the files doesn't hang it
        const Group *up = group(one->parent);
        if (!up)
            return one->id;
        one = up;
    }
    return one ? Other : QString();
}

QList<const Page *> Catalog::in(const QString &id) const
{
    QList<const Page *> out;
    for (const Page &page : m_pages)
        if (!id.isEmpty() && page.group == id)
            out << &page;
    return out;
}

QList<const Group *> Catalog::parts(const QString &id) const
{
    QList<const Group *> out;
    if (const Group *one = group(id))
        out << one;
    for (const Group &one : m_groups)
        if (one.id != id && root(one.id) == id)
            out << &one;
    return out;
}

QList<const Group *> Catalog::roots() const
{
    QSet<QString> used;
    for (const Page &page : m_pages)
        used << root(page.group);
    QList<const Group *> out;
    for (const Group &one : m_groups)
        if (used.contains(one.id))
            out << &one;
    return out;
}

QString Catalog::path(const Page &page) const
{
    const Group *near = group(page.group), *top = group(root(page.group));
    if (!near || !top)
        return {};
    return near == top ? top->name : top->name + u" › "_s + near->name;
}

QString Catalog::resolve(const QString &asked) const
{
    QString id = asked.trimmed();
    if (id.endsWith(".desktop"_L1))
        id.chop(8);
    if (page(id))
        return id;
    if (page(u"kcm_"_s + id))
        return u"kcm_"_s + id;
    const auto all = roots();
    return std::ranges::any_of(all, [&](const Group *one) { return one->id == id; }) ? id : QString();
}

QList<Hit> Catalog::find(const QString &asked) const
{
    const QString all = fold(asked);
    const QStringList words = all.split(u' ', Qt::SkipEmptyParts);
    QList<Hit> out;
    if (words.isEmpty())
        return out;
    const auto any = [](const QStringList &in, auto test) { return std::ranges::any_of(in, test); };
    for (const Page &page : m_pages) {
        // every word has to be somewhere; where the weakest one is found says how good it is
        int least = 100;
        for (const QString &word : words) {
            const auto same = [&](const QString &one) { return one == word; };
            const auto starts = [&](const QString &one) { return begins(one, word); };
            const auto holds = [&](const QString &one) { return word.size() > 2 && one.contains(word); };
            const int score = any(page.names, starts) ? 80 : any(page.words, same) ? 60 : any(page.words, starts) ? 50 : any(page.names, holds) ? 40 : begins(page.text, word) ? 30 : any(page.words, holds) ? 20 : 0;
            least = qMin(least, score);
        }
        if (!least)
            continue;
        const auto whole = [&](const QString &one) { return one == all; };
        const auto front = [&](const QString &one) { return one.startsWith(all); };
        if (any(page.names, whole))
            least = 100;
        else if (any(page.common, whole))
            least = 95;
        else if (any(page.names, front))
            least = 90;
        else if (any(page.words, whole))
            least = 85;
        else if (words.size() > 1 && any(page.words, front))
            least = 70;
        out << Hit{&page, least};
    }
    std::ranges::stable_sort(out, std::greater(), &Hit::score);
    return out;
}
