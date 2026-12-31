// SPDX-License-Identifier: GPL-3.0-or-later
// Wi-Fi and the cable, over an invented NetworkManager.
#include "lab.h"
#include "nearby.h"

#include <QApplication>
#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

static QStringList said;

class TestNetwork : public QObject
{
    Q_OBJECT
    std::unique_ptr<Nearby::System> m_system;
    std::unique_ptr<Network> m_net;
    QVariantMap one(const QString &name) const
    {
        const auto all = m_net->wifi();
        for (const QVariant &network : all)
            if (network.toMap()[u"name"_s] == name)
                return network.toMap();
        return {};
    }

private Q_SLOTS:
    void init()
    {
        m_system = std::make_unique<Nearby::System>();
        QVERIFY(m_system->start());
        m_net = std::make_unique<Network>();
        QVERIFY(!m_net->available()); // nothing is asked before the page is open
        m_net->watch(true);
        QTRY_COMPARE(m_net->wifi().size(), 6);
        QTRY_VERIFY(one(u"Lighthouse"_s)[u"canShare"_s].toBool());
        m_system->calls.clear();
    }
    void cleanup()
    {
        m_net.reset();
        m_system.reset();
    }
    void nearby()
    {
        QCOMPARE(one(u"Lighthouse"_s)[u"strength"_s].toInt(), 88); // the best of two
        QCOMPARE(one(u"Harbor Office"_s)[u"security"_s], u"other"_s);
        QCOMPARE(one(u"Grandma's"_s)[u"strength"_s].toInt(), -1);
        QCOMPARE(m_net->wifi().first().toMap()[u"name"_s], u"Lighthouse"_s); // a known one first
        m_net->scan();
        QVERIFY(m_net->scanning());
        QTRY_VERIFY(!m_net->scanning());
        QCOMPARE(m_system->calls, QStringList{u"scan"_s});
        m_net->setWifiOn(false);
        QTRY_VERIFY(m_net->wifi().isEmpty());
        QVERIFY(m_net->hasWifi() && !m_net->wifiOn());
    }
    void known()
    {
        m_net->toggleWifi(u"Lighthouse"_s);
        QTRY_VERIFY(one(u"Lighthouse"_s)[u"busy"_s].toBool() && m_system->next == 2);
        QTest::qWait(300);
        m_system->state(Nearby::nm("a/1"), 2);
        QTRY_VERIFY(one(u"Lighthouse"_s)[u"connected"_s].toBool());
        QCOMPARE(one(u"Lighthouse"_s)[u"address"_s], u"192.0.2.17"_s);
        m_net->toggleWifi(u"Lighthouse"_s);
        QTRY_VERIFY(!one(u"Lighthouse"_s)[u"connected"_s].toBool());
        QCOMPARE(m_system->calls, QStringList({u"activate home wifi"_s, u"deactivate"_s}));
        m_net->forgetWifi(u"Lighthouse"_s);
        QTRY_VERIFY(!one(u"Lighthouse"_s)[u"known"_s].toBool());
        QCOMPARE(m_system->calls.last(), u"delete home"_s);
    }
    void password() // asked for, wrong, and right
    {
        m_system->wrong = u"not this one"_s;
        m_net->toggleWifi(u"Neighbors 5G"_s);
        QCOMPARE(m_net->prompt()[u"name"_s], u"Neighbors 5G"_s);
        QCOMPARE(m_net->prompt()[u"minimum"_s].toInt(), 1); // WPA3
        QCOMPARE(m_system->calls, QStringList());
        m_net->join(m_system->wrong);
        QVERIFY(m_net->prompt().isEmpty());
        QTRY_VERIFY(m_net->prompt()[u"wrong"_s].toBool());
        QTRY_VERIFY(m_system->calls.contains(u"add Neighbors 5G sae"_s) && std::ranges::any_of(m_system->calls, [](const QString &c) { return c.startsWith("delete new"_L1); })); // it isn't kept
        m_net->join(u"this one"_s);
        QTRY_COMPARE(m_system->given, u"this one"_s);
        QTRY_VERIFY(one(u"Neighbors 5G"_s)[u"busy"_s].toBool());
        const QStringList before = m_system->net.keys().isEmpty() ? QStringList() : QStringList{Nearby::nm("a/") + QString::number(m_system->next - 1)};
        QTest::qWait(250);
        m_system->state(before.value(0), 2);
        QTRY_VERIFY(one(u"Neighbors 5G"_s)[u"connected"_s].toBool() && one(u"Neighbors 5G"_s)[u"known"_s].toBool());
        // of this user alone, so that no administrator is needed
        QVERIFY(std::ranges::any_of(m_system->saved, [](const NmSettings &s) { return s[u"connection"_s].contains(u"permissions"_s); }));
    }
    void refused()
    {
        m_system->refuses = true;
        m_net->toggleWifi(u"Lighthouse"_s);
        QTRY_VERIFY(one(u"Lighthouse"_s)[u"failed"_s].toBool());
        m_system->refuses = false;
    }
    void more()
    {
        QSignalSpy more(m_net.get(), &Network::needsMore);
        m_net->toggleWifi(u"Harbor Office"_s); // wants an account
        QCOMPARE(more.size(), 1);
        QVERIFY(m_net->prompt().isEmpty() && m_system->calls.isEmpty());
        m_net->toggleWifi(u"Café <b>Azul</b>"_s); // open: at once
        QTRY_VERIFY(m_system->calls.contains(u"add Café <b>Azul</b> "_s));
    }
    void cable()
    {
        QCOMPARE(m_net->wired().size(), 1);
        const QString path = m_net->wired()[0].toMap()[u"path"_s].toString();
        m_net->toggleWired(path);
        QTRY_COMPARE(m_system->calls, QStringList{u"activate  port"_s});
        QTest::qWait(250);
        m_system->state(Nearby::nm("a/1"), 2);
        QTRY_VERIFY(m_net->wired()[0].toMap()[u"connected"_s].toBool());
        QCOMPARE(m_net->way(), u"wired"_s);
        m_net->toggleWired(path);
        QTRY_VERIFY(!m_net->wired()[0].toMap()[u"connected"_s].toBool());
    }
    void sharing()
    {
        m_net->share(u"Lighthouse"_s);
        QVERIFY(m_net->shared()[u"waiting"_s].toBool() && m_net->code().isNull());
        QTRY_VERIFY(!m_net->shared()[u"waiting"_s].toBool());
        QCOMPARE(m_net->shared()[u"password"_s], u"in\"vented;1:2\\3,4"_s);
        QVERIFY(m_net->code().width() >= 100);
        m_net->endShare();
        QVERIFY(m_net->shared().isEmpty() && m_net->code().isNull()); // nothing stays
        m_net->share(u"Library"_s); // open: nobody has to be asked
        QVERIFY(m_net->shared()[u"plain"_s].toBool());
        m_net->endShare();
        QCOMPARE(m_system->calls, QStringList{u"secrets home"_s});
        m_net->share(u"Neighbors 5G"_s); // it isn't known
        QVERIFY(m_net->shared().isEmpty());

        QSignalSpy failed(m_net.get(), &Network::failed);
        m_system->refuses = true;
        m_net->share(u"Lighthouse"_s);
        QVERIFY(failed.wait());
        QVERIFY(m_net->shared().isEmpty());
        m_system->refuses = false;
        m_net->share(u"Lighthouse"_s); // closed before the answer
        m_net->endShare();
        QTest::qWait(100);
        QVERIFY(m_net->shared().isEmpty() && m_net->code().isNull());
    }
    void codes()
    {
        QCOMPARE(Network::shareText(u"Home"_s, u"WPA"_s, u"a;b:c\\d,\"e"_s, false), u"WIFI:T:WPA;S:Home;P:a\\;b\\:c\\\\d\\,\\\"e;;"_s);
        QCOMPARE(Network::shareText(u"Ca;fé"_s, u"nopass"_s, {}, true), u"WIFI:T:nopass;S:Ca\\;fé;H:true;;"_s);
    }
    void left() // the page is closed: nothing is known and nothing is heard any more
    {
        m_net->share(u"Lighthouse"_s);
        m_net->watch(false);
        QVERIFY(m_net->wifi().isEmpty() && m_net->shared().isEmpty() && !m_net->available());
        m_system->tell();
        QTest::qWait(300);
        QVERIFY(!m_net->available());
    }
    void nothingIsSaid() // no password in what a program writes
    {
        for (const QString &line : std::as_const(said))
            for (const QString &secret : {u"vented"_s, u"this one"_s, u"another one"_s})
                QVERIFY2(!line.contains(secret), "a password in the log");
        const auto files = QDir(QDir::homePath()).entryList(QDir::Files | QDir::Hidden);
        QCOMPARE(files, QStringList());
    }
};

int main(int argc, char *argv[])
{
    const Lab lab;
    Lab::systemBus();
    QApplication app(argc, argv);
    static QtMessageHandler before;
    before = qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &context, const QString &text) { said << text; before(type, context, text); });
    TestNetwork test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_network.moc"
