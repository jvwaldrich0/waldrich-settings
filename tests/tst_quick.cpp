// SPDX-License-Identifier: GPL-3.0-or-later
// What the first page changes, and through whom: invented tools that write down what they were asked.
#include "icons.h"
#include "lab.h"
#include "quick.h"

#include <KConfig>
#include <KConfigGroup>
#include <QApplication>
#include <QDBusConnection>
#include <QSignalSpy>
#include <QTest>
#include <QWidget>

using namespace Qt::StringLiterals;

class Plasma : public QObject // its desktop
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.PlasmaShell")

public:
    QVariantMap now{{u"wallpaperPlugin"_s, u"org.kde.image"_s}, {u"Image"_s, u"file:///pictures/a%20b.png"_s}};
    QStringList asked;

public Q_SLOTS:
    QVariantMap wallpaper(uint) { return now; }
    void setWallpaper(const QString &plugin, const QVariantMap &with, uint screen) { asked << plugin + u' ' + with.value(u"Picture"_s).toString() + u' ' + QString::number(screen); }
    uint color() { return 0xff123456; }
};

class Accent : public QObject // the service that paints
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.plasmashell.accentColor")

public:
    QStringList asked;

public Q_SLOTS:
    void setAccentColor(uint color)
    {
        KConfig config(u"kdeglobals"_s);
        KConfigGroup general = config.group(u"General"_s);
        asked << QString::number(color, 16) + (general.readEntry("accentColorFromWallpaper", false) ? u" listened"_s : u" ignored"_s);
        color ? general.writeEntry("AccentColor", QColor::fromRgb(color)) : general.deleteEntry("AccentColor");
        config.sync();
    }
};

static const Lab *lab;
static KConfigGroup globals(const QString &group) { return KConfig(u"kdeglobals"_s).group(group); }

class TestQuick : public QObject
{
    Q_OBJECT
    Plasma m_plasma;
    Accent m_accent;
    QString told() const { return lab->read(u"told"_s); }
    static bool done(const Quick &quick)
    {
        return QTest::qWaitFor([&] { return quick.working().isEmpty(); });
    }

private Q_SLOTS:
    void initTestCase()
    {
        const QByteArray tell = "#!/bin/sh\necho \"${0##*/} $*\" >> '" + lab->path(u"told"_s).toUtf8() + "'\n";
        lab->write(u"bin/plasma-apply-colorscheme"_s, tell, true);
        lab->write(u"bin/plasma-apply-wallpaperimage"_s, tell + "case $1 in *bad*) echo first; echo No such picture; exit 1 ;; esac\n", true);
        const QByteArray file = "'" + lab->path(u"config/waldrich/appearance.json"_s).toUtf8() + "'";
        lab->write(u"bin/waldrich-look"_s, tell + "[ \"$1\" = show ] || exit 0\nif [ -f " + file + " ]; then while read -r line; do echo \"$line\"; done < " + file + "; else echo '{\"applied\": false}'; fi\n", true);
        for (const auto &[name, color] : {std::pair("NordLight", "240,240,240"), {"NordDark", "20,20,20"}, {"Sun", "250,250,250"}})
            lab->write(u"share/color-schemes/%1.colors"_s.arg(QLatin1StringView(name)), QByteArray("[Colors:Window]\nBackgroundNormal=") + color + "\n");
        auto bus = QDBusConnection::sessionBus();
        QVERIFY(bus.registerObject(u"/PlasmaShell"_s, &m_plasma, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerObject(u"/AccentColor"_s, &m_accent, QDBusConnection::ExportAllSlots));
        QVERIFY(bus.registerService(u"org.kde.plasmashell"_s) && bus.registerService(u"org.kde.plasmashell.accentColor"_s));
    }
    void init()
    {
        QFile::remove(lab->path(u"told"_s));
        QFile::remove(lab->path(u"config/kdeglobals"_s));
        QFile::remove(lab->path(u"config/waldrich/appearance.json"_s));
        m_accent.asked.clear();
        m_plasma.asked.clear();
    }

    void twins()
    {
        const QHash<QString, bool> all{{u"NordLight"_s, false}, {u"NordDark"_s, true}, {u"Sun"_s, false}, {u"Sea"_s, false}, {u"SeaDark"_s, true}, {u"LiarDark"_s, false}, {u"Liar"_s, false}};
        QCOMPARE(Quick::twin(u"NordLight"_s, true, all), u"NordDark"_s);
        QCOMPARE(Quick::twin(u"NordDark"_s, false, all), u"NordLight"_s);
        QCOMPARE(Quick::twin(u"NordDark"_s, true, all), u"NordDark"_s);
        QCOMPARE(Quick::twin(u"Sea"_s, true, all), u"SeaDark"_s);
        QCOMPARE(Quick::twin(u"SeaDark"_s, false, all), u"Sea"_s);
        QCOMPARE(Quick::twin(u"Sun"_s, true, all), u"BreezeDark"_s);
        QCOMPARE(Quick::twin(u"Liar"_s, true, all), u"BreezeDark"_s); // the name says dark, its colors don't
        QCOMPARE(Quick::twin({}, false, all), u"BreezeLight"_s);
    }
    void modeOfPlasma()
    {
        lab->write(u"config/kdeglobals"_s, "[General]\nColorScheme=NordLight\n[KDE]\nAutomaticLookAndFeel=true\n");
        QWidget window;
        Quick quick(&window);
        QVERIFY(quick.automatic() && !quick.look());
        quick.setDark(true);
        QCOMPARE(quick.working(), u"mode"_s);
        QVERIFY(done(quick));
        QVERIFY(told().contains("plasma-apply-colorscheme NordDark\n"_L1));
        QVERIFY(!globals(u"KDE"_s).readEntry("AutomaticLookAndFeel", true)); // or it would change back
        QVERIFY(!quick.automatic());
    }
    void accentOfPlasma()
    {
        QWidget window;
        Quick quick(&window);
        QCOMPARE(quick.accent(), QString());
        quick.setAccent(u"#e93a3a"_s);
        QVERIFY(done(quick));
        QCOMPARE(quick.accent(), u"#e93a3a"_s);
        quick.setAccent(u"wallpaper"_s);
        QVERIFY(done(quick));
        QCOMPARE(quick.accent(), u"wallpaper"_s);
        quick.setAccent({});
        QVERIFY(done(quick));
        QCOMPARE(quick.accent(), QString());
        QCOMPARE(m_accent.asked, QStringList({u"ffe93a3a listened"_s, u"ff123456 listened"_s, u"0 listened"_s}));
    }
    void accentWithoutPlasma()
    {
        QDBusConnection::sessionBus().unregisterService(u"org.kde.plasmashell.accentColor"_s);
        QWidget window;
        Quick quick(&window);
        QSignalSpy failed(&quick, &Quick::failed);
        quick.setAccent(u"#e93a3a"_s);
        QVERIFY(done(quick));
        QCOMPARE(failed.size(), 1);
        QCOMPARE(quick.accent(), QString()); // as it was
        QDBusConnection::sessionBus().registerService(u"org.kde.plasmashell.accentColor"_s);
    }
    void lookOfWaldrich()
    {
        QWidget window;
        Quick quick(&window);
        QVERIFY(quick.hasLook());
        QTest::qWait(300);
        QVERIFY(!quick.look());
        // from outside, while it is open
        lab->write(u"config/waldrich/appearance.json"_s, "{\"applied\": true, \"mode\": \"dark\", \"accent\": \"Purple\", \"highContrast\": true, \"colors\": {\"accent\": \"#bf5af2\", \"onAccent\": \"#1d1d1f\"}}\n");
        QTRY_VERIFY(quick.look());
        QCOMPARE(quick.accent(), u"Purple"_s);
        QVERIFY(quick.highContrast());
        QCOMPARE(quick.accents().size(), 5);
        quick.setDark(false);
        QVERIFY(done(quick));
        quick.setAccent(u"Green"_s);
        QVERIFY(done(quick));
        quick.setLook(false);
        QVERIFY(done(quick));
        QVERIFY(told().contains("waldrich-look set mode=light\n"_L1));
        QVERIFY(told().contains("waldrich-look set accent=Green\n"_L1));
        QVERIFY(told().contains("waldrich-look undo\n"_L1));
        QVERIFY(!told().contains("plasma-apply"_L1));
        QCOMPARE(m_accent.asked, QStringList());
        QFile::remove(lab->path(u"config/waldrich/appearance.json"_s));
        QTRY_VERIFY(!quick.look());
    }
    void wallpaper()
    {
        QWidget window;
        Quick quick(&window);
        quick.refresh();
        QTRY_VERIFY(quick.hasDesktop());
        QCOMPARE(quick.wallpaper(), u"/pictures/a b.png"_s);
        quick.setWallpaper(u"/pictures/c.png"_s);
        QVERIFY(done(quick));
        QVERIFY(told().contains("plasma-apply-wallpaperimage /pictures/c.png\n"_L1));
        QSignalSpy failed(&quick, &Quick::failed);
        quick.setWallpaper(u"/bad.png"_s);
        QVERIFY(done(quick));
        QCOMPARE(failed.value(0).value(0).toString(), u"No such picture"_s);
    }
    void collections() // the wallpaper of Waldrich keeps its options
    {
        const QVariantMap before = std::exchange(m_plasma.now, {{u"wallpaperPlugin"_s, u"lu.waldrich.wallpaper"_s}, {u"Picture"_s, u"/pictures/x.png"_s}, {u"Slideshow"_s, false}});
        lab->write(u"y.png"_s, "x");
        QWidget window;
        Quick quick(&window);
        quick.refresh();
        QTRY_COMPARE(quick.wallpaper(), u"/pictures/x.png"_s);
        quick.setWallpaper(lab->path(u"y.png"_s));
        QTRY_COMPARE(m_plasma.asked, QStringList{u"lu.waldrich.wallpaper "_s + lab->path(u"y.png"_s) + u" 0"_s});
        QVERIFY(!told().contains("plasma-apply"_L1));
        m_plasma.now = before;
    }
    void found() // the wallpapers there are, and their pictures in small
    {
        const QString folder = lab->path(u"wallpapers"_s);
        QDir().mkpath(folder + "/Sea/contents/images"_L1);
        QDir().mkpath(folder + "/Empty"_L1);
        for (const QSize size : {QSize(1600, 900), QSize(800, 450), QSize(450, 800)}) {
            QImage image(size, QImage::Format_RGB32);
            image.fill(Qt::blue);
            QVERIFY(image.save(folder + u"/Sea/contents/images/%1x%2.png"_s.arg(size.width()).arg(size.height())));
        }
        lab->write(u"wallpapers/Sea/metadata.json"_s, "{\"KPlugin\": {\"Name\": \"The sea\"}}");
        lab->write(u"wallpapers/notes.txt"_s, "x");
        const QVariantList all = Quick::findWallpapers({folder});
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].toMap().value(u"name"_s), u"The sea"_s);
        const QString picture = all[0].toMap().value(u"picture"_s).toUrl().toLocalFile();
        QVERIFY(picture.endsWith("/800x450.png"_L1));
        QCOMPARE(Thumbnails::of(picture).size(), QSize(512, 288));
        QCOMPARE(QDir(lab->path(u"cache/thumbnails/x-large"_s)).entryList(QDir::Files).size(), 1);
        QCOMPARE(Thumbnails::of(picture).size(), QSize(512, 288)); // the one that was kept
        QVERIFY(Thumbnails::of(folder + "/none.png"_L1).isNull());
        QSize size;
        const QImage round = Thumbnails().requestImage(u"9/"_s + QString::fromLatin1(QUrl::toPercentEncoding(picture)), &size, QSize(100, 100));
        QCOMPARE(round.size(), QSize(100, 100));
        QCOMPARE(round.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(round.pixelColor(50, 50), QColor(Qt::blue));
    }
};

int main(int argc, char *argv[])
{
    const Lab home;
    lab = &home;
    QApplication app(argc, argv);
    TestQuick test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_quick.moc"
