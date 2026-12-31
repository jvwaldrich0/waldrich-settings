// SPDX-License-Identifier: GPL-3.0-or-later
// The search of the desktop finds the pages with the window closed: the real program, started by a bus of its own.
#include "answers.h"
#include "lab.h"

#include <KRunner/ResultsModel>
#include <KRunner/RunnerManager>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QGuiApplication>
#include <QProcess>
#include <QTest>
#include <algorithm>
#include <signal.h>

using namespace Qt::StringLiterals;

static const QString App = u"lu.waldrich.Settings"_s, Search = App + u".Search"_s;

static QDBusMessage ask(const QString &interface, const QString &method, const QVariantList &arguments = {})
{
    auto message = QDBusMessage::createMethodCall(Search, u"/runner"_s, interface, method);
    message.setArguments(arguments);
    return QDBusConnection::sessionBus().call(message);
}
static auto match(const QString &query) { return QDBusReply<QList<RemoteMatch>>(ask(u"org.kde.krunner1"_s, u"Match"_s, {query})).value(); }
static void run(const QString &id) { ask(u"org.kde.krunner1"_s, u"Run"_s, {id, QString()}); }
static bool there(const QString &name) { return QDBusConnection::sessionBus().interface()->isServiceRegistered(name); }

class TestAnswers : public QObject
{
    Q_OBJECT
    static qint64 pid() { return QDBusConnection::sessionBus().interface()->servicePid(App); }

private Q_SLOTS:
    void initTestCase()
    {
        qDBusRegisterMetaType<RemoteMatch>();
        qDBusRegisterMetaType<QList<RemoteMatch>>();
    }
    void krunner()
    {
        KRunner::ResultsModel model;
        model.runnerManager()->setAllowedRunners({App});
        const auto find = [&](const QString &query) {
            model.setQueryString(query);
            return QTest::qWaitFor([&] { return !model.querying(); });
        };
        QVERIFY(find(u"m"_s));
        QCOMPARE(model.rowCount(), 0);
        QVERIFY(!there(Search)); // nothing runs before there is something to answer
        QVERIFY(find(u"monitor"_s));
        QVERIFY(model.rowCount() >= 1);
        const auto best = model.getQueryMatch(model.index(0, 0));
        QCOMPARE(best.text(), u"Displays"_s);
        QVERIFY(!best.subtext().isEmpty());
        QCOMPARE(best.matchCategory(), u"Settings"_s);
        QCOMPARE(best.iconName(), App);
        QVERIFY(there(Search));
        model.clear(); // the search is over
        QTRY_VERIFY_WITH_TIMEOUT(!there(Search), 3000);
    }
    void words()
    {
        QCOMPARE(std::get<0>(match(u"tela"_s).value(0)), u"displays"_s);
        QCOMPARE(std::get<0>(match(u"display conf"_s).value(0)), u"kcm_kscreen"_s);
        QCOMPARE(std::get<5>(match(u"display conf"_s).value(0)).value(u"subtext"_s).toString(), u"Input & Output › Display"_s);
        const auto all = match(u"modo escuro"_s); // the modules of this computer are here too
        QVERIFY(all.size() <= 5 && std::ranges::any_of(all, [](const RemoteMatch &one) { return std::get<0>(one) == "quick"_L1; }));
        QCOMPARE(std::get<3>(match(u"display"_s).value(0)), 50);
        QCOMPARE(std::get<3>(match(u"monitor"_s).value(0)), 30);
        QCOMPARE(match(u"about lost"_s).size(), 0); // only in a description
        QCOMPARE(match(u" k "_s).size(), 0);
    }
    void open()
    {
        run(u"/etc/passwd"_s); // not a page
        QTest::qWait(300);
        QVERIFY(!there(App));
        run(u"kcm_smserver"_s);
        QTRY_VERIFY_WITH_TIMEOUT(there(App), 20'000);
        const qint64 first = pid();
        QCOMPARE(QProcess::execute(QStringLiteral(BUILD_DIR "/waldrich-settings"), {u"kscreen"_s}), 0); // one window
        QCOMPARE(pid(), first);
        ::kill(pid_t(first), SIGTERM);
        QTRY_VERIFY(!there(App));
    }
    void cleanupTestCase()
    {
        ask(u"org.kde.krunner1"_s, u"Teardown"_s);
        QTRY_VERIFY(!there(Search));
    }
};

int main(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsSet("ANSWERS_HOME")) {
        const Lab lab;
        const auto put = [&](const QString &from, const QString &folder) {
            QFile in(from);
            if (!in.open(QIODevice::ReadOnly))
                qFatal("%s can't be read", qPrintable(from));
            lab.write(folder + from.section(u'/', -1), in.readAll().replace(BIN_DIR "/", BUILD_DIR "/")); // the program that was just built
        };
        put(QStringLiteral(BUILD_DIR "/lu.waldrich.Settings.Search.service"), u"data/dbus-1/services/"_s);
        put(QStringLiteral(BUILD_DIR "/krunner/lu.waldrich.Settings.desktop"), u"data/krunner/dbusplugins/"_s);
        QDir(lab.path()).mkdir(u"run"_s, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("XDG_RUNTIME_DIR", lab.path(u"run"_s).toUtf8());
        qputenv("QT_PLUGIN_PATH", FAKES);
        qputenv("PATH", "/usr/bin");
        qputenv("ANSWERS_HOME", "1");
        // a bus that only starts this program, and nothing of the desktop
        lab.write(u"bus.conf"_s, "<busconfig><type>session</type><listen>unix:tmpdir=/tmp</listen><servicedir>" + lab.path(u"data/dbus-1/services"_s).toUtf8()
                + "</servicedir><policy context=\"default\"><allow send_destination=\"*\" eavesdrop=\"true\"/><allow eavesdrop=\"true\"/><allow own=\"*\"/></policy></busconfig>\n");
        QStringList arguments{u"--config-file="_s + lab.path(u"bus.conf"_s), u"--"_s};
        for (int i = 0; i < argc; ++i)
            arguments << QString::fromLocal8Bit(argv[i]);
        return QProcess::execute(QStringLiteral(DBUS_RUN), arguments);
    }
    QGuiApplication app(argc, argv);
    TestAnswers test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_answers.moc"
