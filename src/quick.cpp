// SPDX-License-Identifier: GPL-3.0-or-later
#include "quick.h"
#include "launch.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <QColorDialog>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDir>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHash>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <QStandardPaths>
#include <QWidget>

using namespace Qt::StringLiterals;

static const QString Shell = u"org.kde.plasmashell"_s, Bar = u"lu.waldrich.Island.Instance"_s, Dock = u"lu.waldrich.waldrichdock"_s, Collections = u"lu.waldrich.wallpaper"_s;

static QDBusMessage plasma(const QString &method, const QVariantList &arguments = {})
{
    auto message = QDBusMessage::createMethodCall(Shell, u"/PlasmaShell"_s, u"org.kde.PlasmaShell"_s, method);
    message.setArguments(arguments);
    message.setAutoStartService(false);
    return message;
}

Quick::Quick(QWidget *window)
    : QObject(window)
    , m_window(window)
    , m_tool(Launch::find(u"waldrich-look"_s))
    , m_globals(KConfigWatcher::create(KSharedConfig::openConfig(u"kdeglobals"_s)))
{
    connect(&m_look, &Look::changed, this, &Quick::changed);
    connect(m_globals.data(), &KConfigWatcher::configChanged, this, &Quick::changed);
    m_process.setProcessChannelMode(QProcess::MergedChannels);
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        const QString said = QString::fromLocal8Bit(m_process.readAll()).trimmed();
        if (status == QProcess::NormalExit && code == 0) {
            next();
            return;
        }
        m_steps.clear();
        next();
        Q_EMIT failed(said.isEmpty() ? tr("It couldn't be changed.") : said.section(u'\n', -1));
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        m_steps.clear();
        next();
        Q_EMIT failed(tr("%1 is missing. It comes with Plasma.").arg(m_process.program()));
    });

    auto *watcher = new QDBusServiceWatcher(Shell, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &Quick::readWallpaper);
    auto *ours = new QDBusServiceWatcher(Bar, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    ours->addWatchedService(Dock);
    connect(ours, &QDBusServiceWatcher::serviceOwnerChanged, this, &Quick::runningChanged);
    QDBusConnection::sessionBus().connect(Shell, u"/PlasmaShell"_s, u"org.kde.PlasmaShell"_s, u"wallpaperChanged"_s, this, SLOT(refresh()));
}

void Quick::run(const QString &what, const QList<Step> &steps)
{
    if (!m_working.isEmpty())
        return;
    m_steps = steps;
    m_working = what;
    Q_EMIT workingChanged();
    next();
}

void Quick::next()
{
    if (!m_steps.isEmpty()) {
        const Step step = m_steps.takeFirst();
        m_process.start(step.program, step.arguments, QIODevice::ReadOnly);
        return;
    }
    m_globals->config()->reparseConfiguration();
    if (m_working == "wallpaper"_L1)
        readWallpaper();
    m_working.clear();
    Q_EMIT workingChanged();
    Q_EMIT changed();
}

// --- colors

QString Quick::scheme() const
{
    return m_globals->config()->group(u"General"_s).readEntry("ColorScheme", u"BreezeLight"_s);
}

bool Quick::automatic() const
{
    return !look() && m_globals->config()->group(u"KDE"_s).readEntry("AutomaticLookAndFeel", false);
}

QString Quick::accent() const
{
    if (look())
        return m_look.look().value(u"accent"_s).toString();
    const KConfigGroup general = m_globals->config()->group(u"General"_s);
    if (general.readEntry("accentColorFromWallpaper", false))
        return u"wallpaper"_s;
    const QColor color = general.readEntry("AccentColor", QColor());
    return color.isValid() && color.alpha() ? color.name() : QString();
}

QVariantList Quick::accents() const
{
    // the named ones of waldrich-look; Plasma takes their colors, and doesn't change them with the mode
    const struct {
        QString id, name, dark, light;
    } all[] = {{u"Blue"_s, tr("Blue"), u"#0a84ff"_s, u"#007aff"_s}, {u"Purple"_s, tr("Purple"), u"#bf5af2"_s, u"#8e35b8"_s}, {u"Claude"_s, tr("Orange"), u"#d97757"_s, u"#d97757"_s},
        {u"Green"_s, tr("Green"), u"#30d158"_s, u"#1d7a37"_s}, {u"Graphite"_s, tr("Graphite"), u"#98989d"_s, u"#5c5c61"_s}};
    const struct {
        QString name, color;
    } plain[] = {{tr("Blue"), u"#3daee9"_s}, {tr("Purple"), u"#9b59b6"_s}, {tr("Pink"), u"#e93d8f"_s}, {tr("Red"), u"#e93a3a"_s}, {tr("Orange"), u"#e9643a"_s}, {tr("Yellow"), u"#e8b53a"_s}, {tr("Green"), u"#3dba5c"_s},
        {tr("Teal"), u"#1abc9c"_s}, {tr("Graphite"), u"#7f8c8d"_s}};
    QVariantList out;
    if (look())
        for (const auto &[id, name, dark, light] : all)
            out << QVariantMap{{u"id"_s, id}, {u"name"_s, name}, {u"dark"_s, dark}, {u"light"_s, light}};
    else
        for (const auto &[name, color] : plain)
            out << QVariantMap{{u"id"_s, color}, {u"name"_s, name}, {u"dark"_s, color}, {u"light"_s, color}};
    return out;
}

QString Quick::twin(const QString &scheme, bool dark, const QHash<QString, bool> &all)
{
    if (all.contains(scheme) && all.value(scheme) == dark)
        return scheme;
    const QString from = dark ? u"Light"_s : u"Dark"_s, to = dark ? u"Dark"_s : u"Light"_s;
    QString swapped = scheme, bare = scheme;
    swapped.replace(from, to);
    bare.remove(from);
    for (const QString &name : {swapped, scheme + to, bare, bare + to})
        if (name != scheme && !name.isEmpty() && all.contains(name) && all.value(name) == dark)
            return name;
    return dark ? u"BreezeDark"_s : u"BreezeLight"_s;
}

void Quick::setDark(bool dark)
{
    if (look()) {
        run(u"mode"_s, {{m_tool, {u"set"_s, dark ? u"mode=dark"_s : u"mode=light"_s}}});
        return;
    }
    QHash<QString, bool> all;
    const QStringList folders = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"color-schemes"_s, QStandardPaths::LocateDirectory);
    for (const QString &folder : folders) {
        const QStringList files = QDir(folder).entryList({u"*.colors"_s}, QDir::Files);
        for (const QString &file : files) {
            const QString name = file.chopped(7);
            if (!all.contains(name)) // the first folder counts
                all.insert(name, KConfig(folder + u'/' + file, KConfig::SimpleConfig).group(u"Colors:Window"_s).readEntry("BackgroundNormal", QColor(Qt::white)).lightnessF() < 0.5);
        }
    }
    if (automatic()) { // or Plasma would change it back at the next hour of it
        KConfigGroup kde = m_globals->config()->group(u"KDE"_s);
        kde.writeEntry("AutomaticLookAndFeel", false, KConfig::Notify);
        kde.sync();
    }
    run(u"mode"_s, {{u"plasma-apply-colorscheme"_s, {twin(scheme(), dark, all)}}});
}

void Quick::setAccent(const QString &accent)
{
    if (look()) {
        run(u"accent"_s, {{m_tool, {u"set"_s, u"accent="_s + accent}}});
        return;
    }
    if (!m_working.isEmpty())
        return;
    QString color = accent;
    if (accent == "wallpaper"_L1) {
        const QDBusMessage reply = QDBusConnection::sessionBus().call(plasma(u"color"_s), QDBus::Block, 1000);
        const QColor found = QColor::fromRgba(reply.arguments().value(0).toUInt());
        color = reply.type() == QDBusMessage::ReplyMessage && found.alpha() ? found.name() : QString();
        if (color.isEmpty()) {
            Q_EMIT failed(tr("Plasma found no color in this wallpaper."));
            return;
        }
    }
    // The service of Plasma that paints the desktop in an accent is there for the one of the wallpaper, and only listens
    // while that is on. (plasma-apply-colorscheme --accent-color asks the same one, and says it worked when it didn't.)
    const bool before = m_globals->config()->group(u"General"_s).readEntry("accentColorFromWallpaper", false);
    const auto follow = [this](bool on) {
        KConfigGroup general = m_globals->config()->group(u"General"_s);
        general.writeEntry("accentColorFromWallpaper", on, KConfig::Notify);
        general.sync();
    };
    m_working = u"accent"_s;
    Q_EMIT workingChanged();
    follow(true);
    const QString service = u"org.kde.plasmashell.accentColor"_s;
    auto message = QDBusMessage::createMethodCall(service, u"/AccentColor"_s, service, u"setAccentColor"_s);
    message << (color.isEmpty() ? 0U : QColor(color).rgba());
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 10000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call, follow, before, wallpaper = accent == "wallpaper"_L1] {
        call->deleteLater();
        m_globals->config()->reparseConfiguration(); // the service wrote there
        follow(call->isError() ? before : wallpaper);
        next();
        if (call->isError())
            Q_EMIT failed(tr("The service of Plasma for the accent color doesn't answer."));
    });
}

void Quick::pickAccent()
{
    auto *dialog = new QColorDialog(QColor::fromString(accent().startsWith(u'#') ? accent() : u"#3daee9"_s), m_window);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(tr("Accent color"));
    connect(dialog, &QColorDialog::colorSelected, this, [this](const QColor &color) { setAccent(color.name()); });
    dialog->open();
}

void Quick::setLook(bool on)
{
    if (hasLook() && on != look())
        run(u"look"_s, {{m_tool, {on ? u"apply"_s : u"undo"_s}}});
}

// --- wallpaper

void Quick::refresh()
{
    readWallpaper();
    if (m_wallpapers.isEmpty()) {
        m_wallpapers = findWallpapers(QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"wallpapers"_s, QStandardPaths::LocateDirectory));
        Q_EMIT wallpapersChanged();
    }
}

void Quick::readWallpaper()
{
    auto *call = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(plasma(u"wallpaper"_s, {0U}), 5000), this);
    connect(call, &QDBusPendingCallWatcher::finished, this, [this, call] {
        call->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *call;
        const QVariantMap now = reply.isError() ? QVariantMap() : reply.value();
        m_hasDesktop = !now.isEmpty();
        m_plugin = now.value(u"wallpaperPlugin"_s).toString();
        QString path;
        if (m_plugin == Collections)
            path = now.value(u"Slideshow"_s).toBool() ? now.value(u"Slide"_s).toString() : now.value(u"Picture"_s).toString();
        else if (m_plugin == "org.kde.image"_L1)
            path = now.value(u"Image"_s).toString();
        const QUrl url(path);
        m_wallpaper = QDir::cleanPath(url.isLocalFile() ? url.toLocalFile() : path);
        if (path.isEmpty() || !m_wallpaper.startsWith(u'/'))
            m_wallpaper.clear();
        Q_EMIT wallpaperChanged();
    });
}

QUrl Quick::pictureOf(const QString &path)
{
    const QDir images(path + "/contents/images"_L1);
    if (QFileInfo(path).isFile())
        return QUrl::fromLocalFile(path);
    // the smallest one that is wide: it is only looked at in small
    QString best;
    qint64 least = 0;
    const QFileInfoList all = images.entryInfoList(QDir::Files);
    for (const QFileInfo &file : all) {
        const QSize size = QImageReader(file.filePath()).size();
        const qint64 area = qint64(size.width()) * size.height();
        if (size.width() > size.height() && (best.isEmpty() || area < least)) {
            best = file.filePath();
            least = area;
        }
    }
    if (best.isEmpty() && !all.isEmpty())
        best = all.first().filePath();
    return best.isEmpty() ? QUrl() : QUrl::fromLocalFile(best);
}

QVariantList Quick::findWallpapers(const QStringList &folders)
{
    QVariantList out;
    QSet<QString> seen;
    for (const QString &folder : folders) {
        const QFileInfoList all = QDir(folder).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
        for (const QFileInfo &one : all) {
            if (seen.contains(one.fileName()))
                continue;
            const QUrl picture = one.isDir() || QImageReader::supportedImageFormats().contains(one.suffix().toLower().toLatin1()) ? pictureOf(one.filePath()) : QUrl();
            if (picture.isEmpty())
                continue;
            seen << one.fileName();
            QString name = one.isDir() ? one.fileName() : one.completeBaseName();
            if (QFile file(one.filePath() + "/metadata.json"_L1); one.isDir() && file.open(QIODevice::ReadOnly))
                name = QJsonDocument::fromJson(file.readAll()).object().value("KPlugin"_L1).toObject().value("Name"_L1).toString(name);
            out << QVariantMap{{u"path"_s, one.filePath()}, {u"name"_s, name}, {u"picture"_s, picture}};
        }
    }
    return out;
}

QUrl Quick::wallpaperPicture() const
{
    return m_wallpaper.isEmpty() ? QUrl() : pictureOf(m_wallpaper);
}

void Quick::setWallpaper(const QString &path)
{
    if (m_plugin == Collections && QFileInfo(path).isFile()) { // it goes on as the wallpaper, with its other options
        const int screens = int(QGuiApplication::screens().size());
        for (int i = 0; i < screens; ++i)
            QDBusConnection::sessionBus().asyncCall(plasma(u"setWallpaper"_s, {Collections, QVariantMap{{u"Picture"_s, path}, {u"Slideshow"_s, false}}, uint(i)}));
        return;
    }
    run(u"wallpaper"_s, {{u"plasma-apply-wallpaperimage"_s, {path}}});
}

void Quick::pickWallpaper()
{
    auto *dialog = new QFileDialog(m_window, tr("Choose a picture"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::ExistingFile);
    QStringList endings;
    const auto formats = QImageReader::supportedImageFormats();
    for (const QByteArray &format : formats)
        endings << u"*."_s + QString::fromLatin1(format);
    dialog->setNameFilter(tr("Pictures") + u" ("_s + endings.join(u' ') + u')');
    connect(dialog, &QFileDialog::fileSelected, this, &Quick::setWallpaper);
    dialog->open();
}

// --- the bar and the dock, with what they offer to everybody

bool Quick::hasBar() const { return !Launch::find(u"waldrich-island"_s).isEmpty(); }
bool Quick::hasDock() const { return !Launch::find(u"waldrichdock"_s).isEmpty(); }

static bool runs(const QString &service)
{
    const auto bus = QDBusConnection::sessionBus();
    return bus.isConnected() && bus.interface()->isServiceRegistered(service);
}
bool Quick::barRuns() const { return runs(Bar); }
bool Quick::dockRuns() const { return runs(Dock); }

// One that runs shows its settings and the second one ends. One that doesn't run starts with this.
void Quick::openBar()
{
    Launch::start(m_window->windowHandle(), Launch::find(u"waldrich-island"_s), {u"--settings"_s});
}

void Quick::openDock()
{
    Launch::start(m_window->windowHandle(), Launch::find(u"waldrichdock"_s), {});
}
