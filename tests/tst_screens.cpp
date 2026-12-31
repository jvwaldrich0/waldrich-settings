// SPDX-License-Identifier: GPL-3.0-or-later
// Changing the screens, with the real program that does it over invented screens: what nobody confirms goes back,
// whatever happens to the window.
#include "screens.h"
#include "invented.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTest>
#include <QWidget>

using namespace Qt::StringLiterals;

static const Lab *lab;

class TestScreens : public QObject
{
    Q_OBJECT
    static QVariantMap one(const Screens &screens, const QString &name)
    {
        const auto all = screens.list();
        for (const QVariant &screen : all)
            if (screen.toMap()[u"name"_s] == name)
                return screen.toMap();
        return {};
    }
    static QString where(const Screens &screens) // name x,y of those that are on, * for the main one
    {
        QStringList out;
        const auto all = screens.list();
        for (const QVariant &value : all)
            if (const QVariantMap screen = value.toMap(); screen[u"on"_s].toBool())
                out << u"%1%2 %3,%4"_s.arg(screen[u"name"_s].toString(), screen[u"main"_s].toBool() ? u"*"_s : QString()).arg(screen[u"x"_s].toInt()).arg(screen[u"y"_s].toInt());
        return out.join(u" | "_s);
    }
    static bool there(Screens &screens)
    {
        screens.watch(true);
        return QTest::qWaitFor([&] { return screens.known(); }) && screens.list().size() == 3;
    }

private Q_SLOTS:
    void init() { Screens::patience = 15000; }
    void read()
    {
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        QCOMPARE(where(screens), u"DP-2 1920,0 | eDP-1* 0,0"_s);
        QCOMPARE(one(screens, u"DP-2"_s)[u"title"_s], u"DP-2"_s);
        QCOMPARE(one(screens, u"DP-2"_s)[u"rate"_s].toInt(), 60);
        QVERIFY(!screens.changed());
        screens.watch(false);
        QVERIFY(!screens.known() && screens.list().isEmpty());
    }
    void change()
    {
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        screens.set(u"DP-2"_s, u"scale"_s, 2.0);
        QCOMPARE(one(screens, u"DP-2"_s)[u"wide"_s].toInt(), 1280);
        screens.set(u"DP-2"_s, u"rotation"_s, 2);
        QCOMPARE(one(screens, u"DP-2"_s)[u"wide"_s].toInt(), 720);
        screens.set(u"DP-2"_s, u"rotation"_s, 1);
        screens.set(u"DP-2"_s, u"scale"_s, 1);
        QVERIFY(!screens.changed()); // as it was
        screens.set(u"DP-2"_s, u"rate"_s, 144);
        screens.set(u"DP-2"_s, u"size"_s, u"1920x1080"_s);
        QCOMPARE(one(screens, u"DP-2"_s)[u"rate"_s].toInt(), 120); // the fastest, as 144 isn't there
        screens.set(u"DP-2"_s, u"size"_s, u"1x1"_s);
        QCOMPARE(one(screens, u"DP-2"_s)[u"width"_s].toInt(), 1920);
        screens.reset();
        screens.set(u"eDP-1"_s, u"size"_s, u"1280x720"_s); // the other one goes along
        QCOMPARE(where(screens), u"DP-2 1280,0 | eDP-1* 0,0"_s);
        screens.reset();
        screens.step(u"DP-2"_s, -1, 0);
        QVERIFY(screens.changed());
        screens.reset();
        screens.move(u"DP-2"_s, -3000, 0);
        QCOMPARE(where(screens), u"DP-2 0,0 | eDP-1* 2560,0"_s);
        screens.set(u"DP-2"_s, u"main"_s, true);
        QCOMPARE(where(screens), u"DP-2* 0,0 | eDP-1 2560,0"_s);
        screens.reset();
        screens.set(u"HDMI-3"_s, u"on"_s, true);
        QCOMPARE(where(screens), u"DP-2 1920,0 | HDMI-3 4480,0 | eDP-1* 0,0"_s);
    }
    void neverTheLast()
    {
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        QSignalSpy failed(&screens, &Screens::failed);
        screens.set(u"eDP-1"_s, u"on"_s, false);
        QCOMPARE(where(screens), u"DP-2* 0,0"_s); // somebody has to be the main one
        screens.set(u"DP-2"_s, u"on"_s, false);
        QCOMPARE(where(screens), u"DP-2* 0,0"_s);
        QCOMPARE(failed.size(), 1);
    }
    void mirrors()
    {
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        screens.set(u"eDP-1"_s, u"mirror"_s, u"DP-2"_s);
        QCOMPARE(where(screens), u"DP-2* 0,0 | eDP-1 0,0"_s);
        screens.set(u"DP-2"_s, u"mirror"_s, u"eDP-1"_s); // not in a circle
        QCOMPARE(one(screens, u"DP-2"_s)[u"mirror"_s], QString());
        screens.set(u"eDP-1"_s, u"mirror"_s, u"HDMI-3"_s); // nor of one that is off
        QCOMPARE(one(screens, u"eDP-1"_s)[u"mirror"_s], u"DP-2"_s);
        screens.set(u"DP-2"_s, u"on"_s, false); // its picture is gone, so the other has its own again
        QCOMPARE(one(screens, u"eDP-1"_s)[u"mirror"_s], QString());
        QCOMPARE(where(screens), u"eDP-1* 0,0"_s);
    }
    void withoutQuestion() // nobody loses the picture by this
    {
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        QSignalSpy settled(&screens, &Screens::settled);
        screens.move(u"DP-2"_s, -3000, 0);
        screens.set(u"DP-2"_s, u"main"_s, true);
        screens.apply();
        QVERIFY(screens.busy());
        QVERIFY(settled.wait());
        QCOMPARE(settled[0][0].toBool(), true);
        QCOMPARE(screens.asking(), 0);
        QCOMPARE(where(screens), u"DP-2* 0,0 | eDP-1 2560,0"_s);
        QVERIFY(!screens.changed());
    }
    void keptOrNot()
    {
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        QSignalSpy settled(&screens, &Screens::settled);
        const auto apply = [&](double scale) {
            screens.set(u"DP-2"_s, u"scale"_s, scale);
            screens.apply();
            return QTest::qWaitFor([&] { return screens.asking() > 0; });
        };
        QVERIFY(apply(2));
        QCOMPARE(screens.asking(), 15);
        screens.set(u"DP-2"_s, u"scale"_s, 3); // not now
        QCOMPARE(one(screens, u"DP-2"_s)[u"scale"_s].toDouble(), 2.0);
        screens.keep();
        QVERIFY(settled.wait());
        QCOMPARE(settled.takeFirst()[0].toBool(), true);
        QCOMPARE(one(screens, u"DP-2"_s)[u"scale"_s].toDouble(), 2.0);

        QVERIFY(apply(1.5));
        screens.back();
        QVERIFY(settled.wait());
        QCOMPARE(settled.takeFirst()[0].toBool(), false);
        QCOMPARE(one(screens, u"DP-2"_s)[u"scale"_s].toDouble(), 2.0);
        QCOMPARE(screens.asking(), 0);
    }
    void nobodyAnswers()
    {
        Screens::patience = 700;
        QWidget window;
        Screens screens(&window);
        QVERIFY(there(screens));
        QSignalSpy settled(&screens, &Screens::settled);
        screens.set(u"eDP-1"_s, u"on"_s, false);
        screens.set(u"DP-2"_s, u"rotation"_s, 8);
        screens.apply();
        QTRY_VERIFY(screens.asking() > 0);
        QCOMPARE(where(screens), u"DP-2* 0,0"_s);
        QVERIFY(settled.wait(3000));
        QCOMPARE(settled[0][0].toBool(), false);
        QCOMPARE(where(screens), u"DP-2 1920,0 | eDP-1* 0,0"_s);
        QCOMPARE(one(screens, u"DP-2"_s)[u"rotation"_s].toInt(), 1);
    }
    void windowGone_data()
    {
        QTest::addColumn<QByteArray>("answer");
        QTest::addColumn<double>("scale");
        QTest::newRow("unanswered") << QByteArray() << 1.0;
        QTest::newRow("after a yes") << QByteArray("{\"do\": \"keep\"}\n") << 2.0;
    }
    void windowGone() // its end of the pipe closes, as when it crashes: what the program did after that is in a file
    {
        QFETCH(QByteArray, answer);
        const QString said = lab->path(u"said"_s);
        QFile::remove(said);
        QProcess keeper;
        keeper.setStandardOutputFile(said);
        keeper.start(Screens::program, {u"--screens"_s});
        const auto lines = [&] { return lab->read(u"said"_s).split(u'\n', Qt::SkipEmptyParts); };
        const auto screens = [&] { // the last ones it told
            QJsonArray out;
            const auto all = lines();
            for (const QString &line : all)
                if (const QJsonObject object = QJsonDocument::fromJson(line.toUtf8()).object(); object.contains("screens"_L1))
                    out = object["screens"_L1].toArray();
            return out;
        };
        QTRY_COMPARE(screens().size(), 3);
        QJsonArray wanted = screens();
        QJsonObject first = wanted[0].toObject();
        first["scale"_L1] = 2;
        wanted[0] = first;
        keeper.write(QJsonDocument(QJsonObject{{u"do"_s, u"apply"_s}, {u"screens"_s, wanted}}).toJson(QJsonDocument::Compact) + '\n');
        QTRY_VERIFY(lab->read(u"said"_s).contains("\"asking\""_L1));
        QCOMPARE(screens()[0]["scale"_L1].toDouble(), 2.0);
        keeper.write(answer);
        keeper.closeWriteChannel();
        QVERIFY(keeper.waitForFinished(5000)); // and it doesn't stay
        QCOMPARE(keeper.exitCode(), 0);
        QTEST(screens()[0]["scale"_L1].toDouble(), "scale");
    }
    void withoutScreens() // a desktop that has no way
    {
        const QString before = std::exchange(Screens::program, u"/nonexistent"_s);
        QWidget window;
        Screens screens(&window);
        screens.watch(true);
        QTRY_VERIFY(screens.known());
        QVERIFY(screens.list().isEmpty() && !screens.changed());
        Screens::program = before;
    }
    void profiles()
    {
        lab->write(u"good.icc"_s, QByteArray(36, 'x') + "acsp" + QByteArray(100, 'x'));
        lab->write(u"bad.icc"_s, QByteArray(200, 'x'));
        lab->write(u"short.icc"_s, "acsp");
        QVERIFY(Screens::isProfile(lab->path(u"good.icc"_s)));
        for (const QString &name : {u"bad.icc"_s, u"short.icc"_s, u"none.icc"_s})
            QVERIFY(!Screens::isProfile(lab->path(name)));
    }
};

int main(int argc, char *argv[])
{
    const Lab home;
    lab = &home;
    inventScreens(home);
    Screens::program = QStringLiteral(PROGRAM);
    QApplication app(argc, argv);
    TestScreens test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_screens.moc"
