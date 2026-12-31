// SPDX-License-Identifier: GPL-3.0-or-later
// Bluetooth, over an invented BlueZ.
#include "lab.h"
#include "nearby.h"

#include <QApplication>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

class TestBluetooth : public QObject
{
    Q_OBJECT
    std::unique_ptr<Nearby::System> m_system;
    std::unique_ptr<Bluetooth> m_blue;
    static QVariantMap one(const QVariantList &all, const QString &name)
    {
        for (const QVariant &device : all)
            if (device.toMap()[u"name"_s] == name)
                return device.toMap();
        return {};
    }
    bool pair(const QString &question) // up to what it wants to know
    {
        m_system->question = question;
        m_blue->scan();
        if (!QTest::qWaitFor([&] { return m_blue->nearby().size() == 2; }))
            return false;
        m_blue->pairDevice(one(m_blue->nearby(), u"Pocket Phone"_s)[u"path"_s].toString());
        return QTest::qWaitFor([&] { return !m_blue->prompt().isEmpty(); });
    }

private Q_SLOTS:
    void init()
    {
        m_system = std::make_unique<Nearby::System>();
        QVERIFY(m_system->start());
        m_blue = std::make_unique<Bluetooth>();
        m_blue->watch(true);
        QTRY_COMPARE(m_blue->paired().size(), 2);
        m_system->calls.clear();
    }
    void cleanup()
    {
        m_blue.reset();
        m_system.reset();
    }
    void paired()
    {
        const QVariantMap first = m_blue->paired()[0].toMap();
        QCOMPARE(first[u"name"_s], u"Quiet Headphones"_s);
        QCOMPARE(first[u"battery"_s].toInt(), 72);
        QVERIFY(first[u"connected"_s].toBool());
        QCOMPARE(m_blue->hostName(), u"invented-laptop"_s);
        const QString mouse = one(m_blue->paired(), u"Travel Mouse"_s)[u"path"_s].toString();
        m_blue->toggle(mouse);
        QTRY_VERIFY(one(m_blue->paired(), u"Travel Mouse"_s)[u"connected"_s].toBool());
        m_blue->toggle(mouse);
        QTRY_VERIFY(!one(m_blue->paired(), u"Travel Mouse"_s)[u"connected"_s].toBool());
        m_system->refuses = true;
        QTRY_VERIFY(!one(m_blue->paired(), u"Travel Mouse"_s)[u"busy"_s].toBool());
        m_blue->toggle(mouse);
        QTRY_VERIFY(one(m_blue->paired(), u"Travel Mouse"_s)[u"failed"_s].toBool());
        m_blue->forget(mouse);
        QTRY_COMPARE(m_blue->paired().size(), 1);
        QCOMPARE(m_system->calls, QStringList({u"dev_2 Connect"_s, u"dev_2 Disconnect"_s, u"dev_2 Connect"_s, u"hci0 RemoveDevice"_s}));
    }
    void switches()
    {
        m_blue->setDiscoverable(true);
        QTRY_VERIFY(m_blue->discoverable());
        m_blue->setPowered(false);
        QTRY_VERIFY(!m_blue->powered());
        QCOMPARE(m_system->calls, QStringList({u"hci0 Discoverable true"_s, u"hci0 Powered false"_s}));
        QSignalSpy failed(m_blue.get(), &Bluetooth::failed);
        m_system->blocked = true;
        m_blue->setPowered(true);
        QVERIFY(failed.wait());
        QVERIFY(!m_blue->powered());
    }
    void sameNumber()
    {
        QVERIFY(pair(u"confirm"_s));
        QCOMPARE(m_blue->prompt()[u"code"_s], u"042917"_s);
        QCOMPARE(m_blue->prompt()[u"name"_s], u"Pocket Phone"_s);
        QVERIFY(!m_blue->scanning()); // it is slow during a search
        m_blue->answer(true);
        QTRY_VERIFY(one(m_blue->paired(), u"Pocket Phone"_s)[u"connected"_s].toBool());
        QVERIFY(m_blue->prompt().isEmpty());
        QVERIFY(m_system->calls.contains(u"dev_4 Trusted true"_s) && m_system->calls.contains(u"bluez UnregisterAgent"_s));
    }
    void otherNumber()
    {
        QVERIFY(pair(u"confirm"_s));
        m_blue->cancelPairing();
        QTRY_COMPARE(m_system->answered, u"org.bluez.Error.Rejected"_s);
        QTRY_VERIFY(!one(m_blue->nearby(), u"Pocket Phone"_s)[u"busy"_s].toBool());
        QVERIFY(m_blue->prompt().isEmpty());
        QVERIFY(one(m_blue->paired(), u"Pocket Phone"_s).isEmpty());
    }
    void typed()
    {
        QVERIFY(pair(u"passkey"_s));
        m_blue->answer(true, u"12a"_s); // not a number
        m_blue->answer(true, {});
        QVERIFY(!m_blue->prompt().isEmpty());
        m_blue->answer(true, u"1234"_s);
        QTRY_COMPARE(m_system->answered, u"1234"_s);
        QTRY_COMPARE(m_blue->paired().size(), 3);
    }
    void pin()
    {
        QVERIFY(pair(u"pin"_s));
        m_blue->answer(true, u"0000"_s);
        QTRY_COMPARE(m_system->answered, u"0000"_s);
        QTRY_COMPARE(m_blue->paired().size(), 3);
    }
    void left() // no search and no question goes on without its page
    {
        QVERIFY(pair(u"confirm"_s));
        m_blue->watch(false);
        QTRY_VERIFY(m_system->calls.contains(u"dev_4 CancelPairing"_s));
        QVERIFY(m_blue->prompt().isEmpty());
        m_blue->watch(true);
        m_blue->scan();
        QTRY_VERIFY(m_system->calls.last() == "hci0 StartDiscovery"_L1);
        m_blue->watch(false);
        QTRY_VERIFY(m_system->calls.last() == "hci0 StopDiscovery"_L1);
    }
};

int main(int argc, char *argv[])
{
    const Lab lab;
    Lab::systemBus();
    QApplication app(argc, argv);
    TestBluetooth test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_bluetooth.moc"
