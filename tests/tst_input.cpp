// SPDX-License-Identifier: GPL-3.0-or-later
// Keyboard, mouse, touchpad and tablet: what is written for KWin, and what is asked of it.
#include "catalog.h"
#include "keyboard.h"
#include "lab.h"
#include "nearby.h"
#include "pointers.h"

#include <KConfig>
#include <KConfigGroup>
#include <QApplication>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

static const Lab *lab;

class Told : public QObject // KWin, who hears that the layouts changed
{
    Q_OBJECT

public:
    int times = 0;

public Q_SLOTS:
    void hear() { ++times; }
};

class TestInput : public QObject
{
    Q_OBJECT
    Told m_told;
    static KConfigGroup group(const QString &file, const QString &name) // as it is on the disk now
    {
        static std::unique_ptr<KConfig> config;
        config = std::make_unique<KConfig>(file, KConfig::NoGlobals);
        return config->group(name);
    }
    static QStringList names(const Keyboard &keyboard)
    {
        QStringList out;
        const auto all = keyboard.layouts();
        for (const QVariant &one : all)
            out << one.toMap()[u"id"_s].toString();
        return out;
    }

private Q_SLOTS:
    void initTestCase()
    {
        lab->write(u"share/X11/xkb/rules/evdev.xml"_s, "<?xml version=\"1.0\"?><xkbConfigRegistry><modelList><model><configItem><name>pc105</name><description>No layout</description></configItem></model></modelList>\n"
            "<layoutList><layout><configItem><name>us</name><description>English (US)</description></configItem><variantList><variant><configItem><name>intl</name><description>English (US, intl.)</description></configItem></variant></variantList></layout>\n"
            "<layout><configItem><name>br</name><description>Portuguese (Brazil)</description></configItem></layout><layout><configItem><name>es</name><description>Spanish</description></configItem></layout>\n"
            "<layout><configItem><name>de</name><description>German</description></configItem></layout><layout><configItem><name>fr</name><description>French</description></configItem></layout></layoutList>\n"
            "<optionList><group><configItem><name>grp</name><description>Not one either</description></configItem></group></optionList></xkbConfigRegistry>\n");
        QVERIFY(QDBusConnection::sessionBus().connect({}, u"/Layouts"_s, u"org.kde.keyboard"_s, u"reloadConfig"_s, &m_told, SLOT(hear())));
    }
    void init()
    {
        for (const QString &file : {u"kxkbrc"_s, u"kcminputrc"_s, u"kwinrc"_s})
            QFile::remove(lab->path(u"config/"_s + file));
        m_told.times = 0;
    }
    void layouts()
    {
        Keyboard keyboard(nullptr);
        keyboard.watch(true);
        QVERIFY(keyboard.layouts().isEmpty());
        QCOMPARE(keyboard.all().size(), 6);
        QCOMPARE(keyboard.all()[0].toMap()[u"name"_s], u"English (US)"_s);
        keyboard.add(u"br"_s);
        QFile file(lab->path(u"config/kxkbrc"_s));
        QVERIFY(file.open(QIODevice::ReadOnly) && !file.readAll().contains('\\')); // KWin would take "\\0" for a variant
        keyboard.add(u"us:intl"_s);
        keyboard.add(u"br"_s); // twice
        keyboard.add(u"xx"_s); // there is none
        QCOMPARE(names(keyboard), QStringList({u"br"_s, u"us:intl"_s}));
        QCOMPARE(keyboard.layouts()[1].toMap()[u"name"_s], u"English (US, intl.)"_s);
        QCOMPARE(keyboard.all().size(), 4);
        keyboard.move(u"us:intl"_s, -1);
        keyboard.move(u"us:intl"_s, -1); // it is the first
        const KConfigGroup kept = group(u"kxkbrc"_s, u"Layout"_s);
        QVERIFY(kept.readEntry("Use", false));
        QCOMPARE(kept.readEntry("LayoutList"), u"us,br"_s);
        QCOMPARE(kept.readEntry("VariantList"), u"intl,"_s);
        QTRY_COMPARE(m_told.times, 3);
        for (const QString &id : {u"es"_s, u"de"_s, u"fr"_s})
            keyboard.add(id);
        QVERIFY(keyboard.full());
        QCOMPARE(keyboard.layouts().size(), 4);
        for (const QString &id : names(keyboard))
            keyboard.remove(id);
        QVERIFY(!group(u"kxkbrc"_s, u"Layout"_s).readEntry("Use", true)); // the system decides again
    }
    void labels() // what somebody gave a layout in System Settings stays with it
    {
        lab->write(u"config/kxkbrc"_s, "[Layout]\nUse=true\nLayoutList=us,br\nVariantList=,\nDisplayNames=EN,PT\nOptions=caps:escape,grp:toggle\nResetOldOptions=true\n");
        Keyboard keyboard(nullptr);
        keyboard.watch(true);
        QCOMPARE(keyboard.switchKey(), u"grp:toggle"_s);
        keyboard.move(u"br"_s, -1);
        keyboard.setSwitchKey(u"grp:alt_shift_toggle"_s);
        KConfigGroup kept = group(u"kxkbrc"_s, u"Layout"_s);
        QCOMPARE(kept.readEntry("DisplayNames"), u"PT,EN"_s);
        QCOMPARE(kept.readEntry("Options"), u"caps:escape,grp:alt_shift_toggle"_s);
        keyboard.setSwitchKey({});
        QCOMPARE(group(u"kxkbrc"_s, u"Layout"_s).readEntry("Options"), u"caps:escape"_s);
        QVERIFY(group(u"kxkbrc"_s, u"Layout"_s).readEntry("ResetOldOptions", false));
    }
    void repeating()
    {
        Keyboard keyboard(nullptr);
        keyboard.watch(true);
        QVERIFY(keyboard.repeats());
        QCOMPARE(keyboard.delay(), 600);
        QCOMPARE(keyboard.numLock(), 2);
        keyboard.setRepeats(false);
        keyboard.setDelay(1);
        keyboard.setRate(40);
        keyboard.setNumLock(0);
        const KConfigGroup kept = group(u"kcminputrc"_s, u"Keyboard"_s);
        QCOMPARE(kept.readEntry("KeyRepeat"), u"nothing"_s);
        QCOMPARE(kept.readEntry("RepeatDelay", 0), 100);
        QCOMPARE(kept.readEntry("RepeatRate", 0.0), 40.0);
        QCOMPARE(kept.readEntry("NumLock", 9), 0);
        KConfig other(u"kcminputrc"_s, KConfig::NoGlobals); // System Settings, meanwhile
        QSignalSpy changed(&keyboard, &Keyboard::changed);
        other.group(u"Keyboard"_s).writeEntry("RepeatDelay", 450, KConfig::Notify);
        other.sync();
        QTRY_COMPARE(keyboard.delay(), 450);
    }
    void methods()
    {
        Keyboard keyboard(nullptr);
        keyboard.watch(true);
        QCOMPARE(keyboard.method(), QString());
        lab->write(u"bin/fcitx5"_s, "#!/bin/sh\n", true);
        keyboard.watch(true);
        QCOMPARE(keyboard.method(), u"Fcitx 5"_s);
        QVERIFY(!keyboard.canUseMethod() && !keyboard.canConfigureMethod());
        lab->write(u"share/applications/org.fcitx.Fcitx5.desktop"_s, "[Desktop Entry]\nType=Application\nName=Fcitx 5\nExec=fcitx5\nX-KDE-Wayland-VirtualKeyboard=true\n");
        keyboard.watch(true);
        QVERIFY(keyboard.canUseMethod() && !keyboard.usesMethod());
        keyboard.setUsesMethod(true);
        QVERIFY(keyboard.usesMethod());
        QCOMPARE(group(u"kwinrc"_s, u"Wayland"_s).readPathEntry("InputMethod", QString()), lab->path(u"share/applications/org.fcitx.Fcitx5.desktop"_s));
        keyboard.setUsesMethod(false);
        QCOMPARE(group(u"kwinrc"_s, u"Wayland"_s).readPathEntry("InputMethod", QString()), QString());
    }
    void pointers()
    {
        Pointers none(nullptr);
        none.refresh();
        QTRY_VERIFY(none.known());
        QVERIFY(!none.available()); // no KWin, as on X11

        Nearby::Input input(false);
        QVERIFY(input.start(Pointers::service));
        Pointers pointers(nullptr);
        pointers.refresh();
        QTRY_VERIFY(pointers.available() && pointers.mice().size() == 1);
        QCOMPARE(pointers.touchpads().size(), 1);
        QVERIFY(pointers.tablets().isEmpty());
        pointers.set(u"event3"_s, u"pointerAcceleration"_s, 0.4);
        QCOMPARE(pointers.mice()[0].toMap()[u"pointerAcceleration"_s].toDouble(), 0.4); // at once
        pointers.set(u"event5"_s, u"tapToClick"_s, true);
        pointers.set(u"event5"_s, u"pointerAccelerationProfileFlat"_s, true);
        pointers.set(u"event5"_s, u"invented"_s, true);
        pointers.set(u"event9"_s, u"tapToClick"_s, true);
        QTRY_COMPARE(input.calls, QStringList({u"event3 pointerAcceleration 0.4"_s, u"event5 tapToClick true"_s, u"event5 pointerAccelerationProfileFlat true"_s}));
        QTRY_VERIFY(!pointers.touchpads()[0].toMap()[u"pointerAccelerationProfileAdaptive"_s].toBool()); // what KWin made of it

        const Nearby::Input more; // a tablet is plugged in
        input.devices = more.devices;
        input.plug(true, u"event7"_s);
        QTRY_COMPARE(pointers.tablets().size(), 1);
        QDBusConnection::sessionBus().unregisterObject(u"/org/kde/KWin/InputDevice"_s, QDBusConnection::UnregisterTree);
        QDBusConnection::sessionBus().unregisterService(Pointers::service);
    }
    void tablet()
    {
        Nearby::Input input;
        QVERIFY(input.start(Pointers::service));
        Pointers pointers(nullptr);
        pointers.refresh();
        QTRY_COMPARE(pointers.tablets().size(), 1);
        const QVariantMap one = pointers.tablets()[0].toMap(), pen = one[u"pen"_s].toMap(), pad = one[u"pad"_s].toMap();
        QCOMPARE(one[u"name"_s], u"Invented Tablet M"_s);
        QCOMPARE(pen[u"inputArea"_s].toRectF(), QRectF(0, 0, 1, 1));
        QCOMPARE(pen[u"size"_s].toSizeF(), QSizeF(216, 135));
        QCOMPARE(pad[u"tabletPadButtonCount"_s].toInt(), 4);
        pointers.setArea(u"event7"_s, 0.8, -1, 0.5, 0.01); // it stays on the tablet
        QTRY_COMPARE(input.calls, QStringList{u"event7 inputArea 0.5 0 0.5 0.1"_s});
        input.calls.clear();
        pointers.setScreen(u"event7"_s, u"*"_s);
        pointers.setScreen(u"event7"_s, u"DP-1"_s);
        pointers.set(u"event7"_s, u"pressureCurve"_s, u"0,0.4;0.6,1;"_s);
        QTRY_COMPARE(input.calls, QStringList({u"event7 mapToWorkspace true"_s, u"event7 mapToWorkspace false"_s, u"event7 outputName DP-1"_s, u"event7 pressureCurve 0,0.4;0.6,1;"_s}));

        const QString name = pad[u"name"_s].toString();
        QCOMPARE(pointers.button(false, name, 0), QString());
        pointers.setButton(false, name, 0, u"Ctrl+Z"_s);
        pointers.setButton(false, name, 1, u"Disabled"_s);
        pointers.setButton(true, pen[u"name"_s].toString(), 331, u"Ctrl+Shift+Z"_s);
        QCOMPARE(pointers.button(false, name, 0), u"Ctrl+Z"_s);
        QCOMPARE(pointers.button(false, name, 1), u"Disabled"_s);
        const KConfig kept(u"kcminputrc"_s, KConfig::NoGlobals);
        QCOMPARE(kept.group(u"ButtonRebinds"_s).group(u"Tablet"_s).group(name).readEntry("0", QStringList()), QStringList({u"Key"_s, u"Ctrl+Z"_s}));
        QCOMPARE(kept.group(u"ButtonRebinds"_s).group(u"TabletTool"_s).group(pen[u"name"_s].toString()).readEntry("331", QStringList()), QStringList({u"Key"_s, u"Ctrl+Shift+Z"_s}));
        pointers.setButton(false, name, 0, {});
        QCOMPARE(pointers.button(false, name, 0), QString());
        QDBusConnection::sessionBus().unregisterObject(u"/org/kde/KWin/InputDevice"_s, QDBusConnection::UnregisterTree);
        QDBusConnection::sessionBus().unregisterService(Pointers::service);
    }
    void udev() // for the search, which has no KWin
    {
        const QString before = std::exchange(Catalog::devices, lab->path(u"udev"_s));
        lab->write(u"udev/c13:64"_s, "I:1\nE:ID_INPUT=1\nE:ID_INPUT_MOUSE=1\n");
        QVERIFY(!Catalog::hasTablet());
        lab->write(u"udev/c13:65"_s, "I:1\nE:ID_INPUT=1\nE:ID_INPUT_TABLET=1\nE:X=1\n");
        QVERIFY(Catalog::hasTablet());
        Catalog::devices = before;
    }
};

int main(int argc, char *argv[])
{
    const Lab home;
    lab = &home;
    QApplication app(argc, argv);
    TestInput test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_input.moc"
