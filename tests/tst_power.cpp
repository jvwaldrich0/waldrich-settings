// SPDX-License-Identifier: GPL-3.0-or-later
// The page Power with invented services of the system and an invented module of Plasma.
#include "catalog.h"
#include "fakes.h"
#include "lab.h"
#include "power.h"

#include <QApplication>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestPower : public QObject
{
    Q_OBJECT
    FakeSystem m_system;
    std::unique_ptr<Power> m_power;
    void open()
    {
        m_power = std::make_unique<Power>(nullptr);
        m_power->watch(Catalog(u"wayland"_s).page(u"kcm_powerdevilprofilesconfig"_s)->module, std::make_shared<QQmlEngine>());
    }
    static QString kept(const char *what) { return QSettings().value(QLatin1StringView(what)).toString(); }

private Q_SLOTS:
    void initTestCase() { QVERIFY(m_system.start()); }
    void init()
    {
        QSettings().clear();
        m_system.profiles.asked.clear();
    }
    void cleanup()
    {
        m_power.reset();
        for (const char *name : {"FAKE_DESKTOP", "FAKE_STOPPED", "FAKE_REFUSES"})
            qunsetenv(name);
    }

    void profile()
    {
        open();
        QTRY_COMPARE(m_power->profiles().size(), 3);
        QCOMPARE(m_power->profile(), u"balanced"_s);
        m_power->setProfile(u"power-saver"_s);
        QTRY_COMPARE(m_power->profile(), u"power-saver"_s);
        m_power->setProfile(u"warp"_s); // there is none
        m_power->setProfile(u"power-saver"_s); // it is set
        QTest::qWait(50);
        QCOMPARE(m_system.profiles.asked, QStringList{u"power-saver"_s});
        m_system.profiles.setActive(u"performance"_s); // by somebody else
        QTRY_COMPARE(m_power->profile(), u"performance"_s);
        QCOMPARE(m_power->profileNote(), QString());
        tellChanged(FakeProfiles::path(), u"org.freedesktop.UPower.PowerProfiles"_s, {{u"PerformanceDegraded"_s, u"high-operating-temperature"_s}});
        QTRY_VERIFY(m_power->profileNote().contains("hot"_L1));
    }
    void batteries()
    {
        open();
        QTRY_COMPARE(m_power->batteries().size(), 2);
        const QVariantMap own = m_power->batteries()[0].toMap(), mouse = m_power->batteries()[1].toMap();
        QCOMPARE(own[u"percent"_s].toInt(), 64);
        QCOMPARE(own[u"state"_s], u"3 h 30 min left"_s);
        QCOMPARE(own[u"health"_s].toInt(), 87);
        QCOMPARE(own[u"cycles"_s].toInt(), 312);
        QCOMPARE(mouse[u"name"_s], u"Wireless Mouse"_s);
        QCOMPARE(mouse[u"health"_s].toInt(), -1); // nobody knows
        m_system.battery.percent = 63;
        tellChanged(m_system.power.devices[0].path(), u"org.freedesktop.UPower.Device"_s, {{u"Percentage"_s, 63.0}});
        QTRY_COMPARE(m_power->batteries()[0].toMap()[u"percent"_s].toInt(), 63);
        m_system.battery.percent = 64;
        const auto before = std::exchange(m_system.power.devices, {});
        Q_EMIT m_system.power.DeviceRemoved(before[0]);
        QTRY_VERIFY(m_power->batteries().isEmpty());
        m_system.power.devices = before;
    }
    void times()
    {
        open();
        QVERIFY(m_power->ready());
        QCOMPARE(m_power->supplies().size(), 2);
        QCOMPARE(m_power->settings(u"AC"_s)[u"off"_s].toInt(), 600);
        m_power->set(u"AC"_s, u"off"_s, 1800);
        m_power->set(u"AC"_s, u"dim"_s, 0);
        m_power->set(u"Battery"_s, u"sleep"_s, 0);
        m_power->set(u"Battery"_s, u"lid"_s, 2);
        m_power->set(u"Battery"_s, u"button"_s, 8);
        m_power->set(u"Battery"_s, u"nonsense"_s, 8);
        QCOMPARE(kept("AC"), u"0 1800 900 1 16"_s); // apart from each other
        QCOMPARE(kept("Battery"), u"300 600 0 2 8"_s);
        QCOMPARE(m_power->settings(u"Battery"_s)[u"sleep"_s].toInt(), 0);
        m_power->set(u"Battery"_s, u"sleep"_s, 120);
        QCOMPARE(kept("Battery"), u"300 600 120 2 8"_s);
        QCOMPARE(m_power->settings(u"Battery"_s)[u"sleepAction"_s].toInt(), 1);
        QCOMPARE(m_power->choices(u"lid"_s).size(), 4);
        QCOMPARE(m_power->choices(u"lid"_s)[2].toMap(), QVariantMap({{u"value"_s, 2}, {u"name"_s, u"Hibernate"_s}}));
    }
    void limit()
    {
        open();
        QCOMPARE(m_power->chargeLimit(), 100);
        QVERIFY(!m_power->canConserve()); // one of both is enough
        QSignalSpy failed(m_power.get(), &Power::failed);
        m_power->setChargeLimit(80);
        QCOMPARE(kept("stop"), u"80"_s);
        QCOMPARE(kept("start"), u"75"_s); // it was above it
        QCOMPARE(failed.size(), 0);
        qputenv("FAKE_REFUSES", "1");
        m_power->setChargeLimit(60);
        QCOMPARE(failed.size(), 1);
        QCOMPARE(m_power->chargeLimit(), 80); // what the hardware says
    }
    void desktop() // nothing it doesn't have
    {
        qputenv("FAKE_DESKTOP", "1");
        open();
        QCOMPARE(m_power->supplies().size(), 1);
        QVERIFY(!m_power->hasLid() && !m_power->hasButton() && !m_power->canConserve());
        QCOMPARE(m_power->chargeLimit(), -1);
        m_power->setChargeLimit(80);
        QCOMPARE(kept("stop"), QString());
    }
    void stopped()
    {
        open();
        QCOMPARE(m_power->problem(), QString());
        qputenv("FAKE_STOPPED", "1");
        QCOMPARE(m_power->problem(), u"It doesn't run."_s);
    }
    void withoutModule()
    {
        m_power = std::make_unique<Power>(nullptr);
        m_power->watch({}, nullptr);
        QTRY_COMPARE(m_power->profiles().size(), 3); // that is there without Plasma
        QVERIFY(!m_power->ready() && m_power->supplies().isEmpty() && m_power->settings(u"AC"_s).isEmpty());
        m_power->rest();
    }
};

int main(int argc, char *argv[])
{
    const Lab lab;
    qputenv("DBUS_SYSTEM_BUS_ADDRESS", qgetenv("DBUS_SESSION_BUS_ADDRESS")); // the one of the test
    QApplication app(argc, argv);
    app.setApplicationName(u"tst_power"_s);
    Lab::onlyFakes();
    TestPower test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_power.moc"
