// SPDX-License-Identifier: GPL-3.0-or-later
// The real window with invented modules: opening, searching, applying, and the question about changes.
#include "lab.h"
#include "shell.h"

#include <QApplication>
#include <QCheckBox>
#include <QQuickItem>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>
#include <QTimer>

static QStringList warnings;
static void hear(QtMsgType type, const QMessageLogContext &, const QString &text)
{
    if (type != QtDebugMsg && text.contains("WaldrichSettings"_L1)) // of our QML, not of a module
        warnings << text;
}

class TestWindow : public QObject
{
    Q_OBJECT
    std::unique_ptr<Shell> m_shell;

    QCheckBox *box() const { return m_shell->findChild<QCheckBox *>(); }
    bool loaded(const QString &page) const
    {
        return QTest::qWaitFor([&] { return m_shell->page() == page && m_shell->module(); });
    }
    bool change() // of the module of widgets, by hand
    {
        m_shell->open(u"kcm_smserver"_s);
        if (!loaded(u"kcm_smserver"_s) || !box())
            return false;
        QTest::mouseClick(box(), Qt::LeftButton, {}, QPoint(8, box()->height() / 2));
        return m_shell->module()->changed();
    }
    bool asking() const { return !m_shell->asking().isEmpty(); }
    void key(Qt::Key key, Qt::KeyboardModifiers with = {}) const
    {
        QTest::keyClick(m_shell->focusWidget() ? m_shell->focusWidget() : m_shell.get(), key, with);
        QTest::qWait(20);
    }
    void type(const QString &text) const { QTest::keyClicks(m_shell->face(), text); }

private Q_SLOTS:
    void initTestCase() { qInstallMessageHandler(hear); }
    void init()
    {
        QSettings().clear();
        warnings.clear();
        m_shell = std::make_unique<Shell>(QString());
        m_shell->show();
        QVERIFY(QTest::qWaitForWindowActive(m_shell.get()));
    }
    void cleanup()
    {
        m_shell.reset();
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join(u'\n')));
    }

    void pages() // every page in every width
    {
        QCOMPARE(m_shell->page(), u"quick"_s);
        QCOMPARE(m_shell->groups().size(), 3);
        for (const int width : {1080, 640, 420})
            for (const QString &page : {u"quick"_s, u"input"_s, u"system"_s, u"other"_s, u"kcm_smserver"_s, u"kcm_kscreen"_s}) {
                m_shell->resize(width, 600);
                m_shell->open(page);
                QCOMPARE(m_shell->page(), page);
                if (page.startsWith("kcm_"_L1))
                    QVERIFY(loaded(page));
                QTest::qWait(30);
            }
    }
    void quickModule()
    {
        m_shell->open(u"kscreen"_s);
        QVERIFY(loaded(u"kcm_kscreen"_s));
        QCOMPARE(m_shell->module()->error(), QString());
        QVERIFY(m_shell->module()->canApply());
        QVERIFY(!m_shell->module()->canDefault());
        QVERIFY(m_shell->module()->widget()->isVisible());
    }
    void apply()
    {
        QVERIFY(change());
        QVERIFY(!m_shell->module()->standard());
        m_shell->module()->apply();
        QVERIFY(!m_shell->module()->changed());
        QVERIFY(QSettings().value(u"works"_s).toBool());
        m_shell->module()->defaults();
        QVERIFY(m_shell->module()->changed() && m_shell->module()->standard());
        m_shell->module()->reset();
        QVERIFY(box()->isChecked());
        QVERIFY(QSettings().value(u"works"_s).toBool());
    }
    void nothingChangedByItself()
    {
        m_shell->open(u"kcm_smserver"_s);
        QVERIFY(loaded(u"kcm_smserver"_s));
        QVERIFY(!m_shell->module()->changed());
        QTest::qWait(250); // it says so once more, later
        QVERIFY(!m_shell->module()->changed());
        m_shell->open(u"quick"_s);
        QCOMPARE(m_shell->page(), u"quick"_s);
    }
    void question()
    {
        QVERIFY(change());
        m_shell->open(u"quick"_s);
        QVERIFY(asking());
        QVERIFY(!m_shell->module()->widget()->isVisible());
        QCOMPARE(m_shell->askingName(), u"Desktop Session"_s);
        m_shell->open(u"input"_s); // from outside, meanwhile
        QCOMPARE(m_shell->page(), u"kcm_smserver"_s);
        QTest::qWait(300);
        key(Qt::Key_Escape); // stay
        QVERIFY(!asking());
        QVERIFY(m_shell->module()->changed() && m_shell->module()->widget()->isVisible());

        m_shell->open(u"input"_s);
        m_shell->answer(u"discard"_s);
        QCOMPARE(m_shell->page(), u"input"_s);
        QVERIFY(!QSettings().value(u"works"_s).toBool());

        QVERIFY(change());
        m_shell->open(u"kcm_kscreen"_s);
        QTest::qWait(300);
        key(Qt::Key_Return); // apply
        QVERIFY(QSettings().value(u"works"_s).toBool());
        QVERIFY(loaded(u"kcm_kscreen"_s));
    }
    void refused()
    {
        qputenv("FAKE_REFUSES", "1");
        QVERIFY(change());
        QSignalSpy failed(m_shell.get(), &Shell::failed);
        m_shell->open(u"quick"_s);
        m_shell->answer(u"apply"_s);
        qunsetenv("FAKE_REFUSES");
        QCOMPARE(failed.size(), 1);
        QCOMPARE(m_shell->page(), u"kcm_smserver"_s); // nothing is lost
        QVERIFY(m_shell->module()->changed());
    }
    void closing()
    {
        QVERIFY(change());
        m_shell->close();
        QVERIFY(asking() && m_shell->isVisible());
        m_shell->close(); // once more changes nothing
        QVERIFY(m_shell->isVisible());
        m_shell->answer(u"stay"_s);
        QVERIFY(m_shell->isVisible());
        m_shell->close();
        QSignalSpy end(qApp, &QCoreApplication::aboutToQuit);
        QTimer::singleShot(0, m_shell.get(), [this] { m_shell->answer(u"discard"_s); });
        QTimer::singleShot(5000, qApp, [] { QCoreApplication::exit(1); });
        QCOMPARE(QCoreApplication::exec(), 0); // the program ends with its window
        QVERIFY(!m_shell->isVisible());
    }
    void broken()
    {
        m_shell->open(u"kcm_broken"_s);
        QVERIFY(loaded(u"kcm_broken"_s));
        QVERIFY(!m_shell->module()->error().isEmpty());
        QVERIFY(!m_shell->module()->widget());
        QTest::qWait(50);
        m_shell->open(u"quick"_s); // and it goes on
        QCOMPARE(m_shell->page(), u"quick"_s);
    }
    void keyboard()
    {
        key(Qt::Key_F, Qt::ControlModifier);
        type(u"logout"_s);
        key(Qt::Key_Return);
        QVERIFY(loaded(u"kcm_smserver"_s));
        QTRY_VERIFY(box() && box()->hasFocus()); // the keyboard is in the module at once
        key(Qt::Key_Left, Qt::AltModifier);
        QCOMPARE(m_shell->page(), u"system"_s);
        key(Qt::Key_F6);
        key(Qt::Key_Up);
        key(Qt::Key_Return);
        QCOMPARE(m_shell->page(), u"input"_s);
        type(u"kscr"_s); // in the list, typing searches
        key(Qt::Key_Escape);
        type(u"pantalla"_s);
        key(Qt::Key_Return);
        QVERIFY(loaded(u"kcm_kscreen"_s));
    }
    void narrow() // the list or the page, and never one over the other
    {
        m_shell->resize(500, 600);
        m_shell->open(u"kcm_smserver"_s);
        QVERIFY(loaded(u"kcm_smserver"_s));
        QTRY_VERIFY(m_shell->module()->widget()->isVisible());
        key(Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(!m_shell->module()->widget()->isVisible());
        type(u"logout"_s);
        key(Qt::Key_Return);
        QTRY_VERIFY(m_shell->module() && m_shell->module()->widget()->isVisible());
        m_shell->resize(1000, 600);
        key(Qt::Key_F, Qt::ControlModifier);
        QTest::qWait(50);
        QVERIFY(m_shell->module()->widget()->isVisible());
    }
    void unknown()
    {
        QSignalSpy failed(m_shell.get(), &Shell::failed);
        m_shell->come(u"kcm_nope"_s, {});
        QCOMPARE(failed.size(), 1);
        QCOMPARE(m_shell->page(), u"quick"_s);
        m_shell->come({}, {});
        QCOMPARE(failed.size(), 1);
    }
    void firstPage()
    {
        m_shell = std::make_unique<Shell>(u"smserver"_s);
        m_shell->show();
        QVERIFY(loaded(u"kcm_smserver"_s));
    }
};

int main(int argc, char *argv[])
{
    const Lab lab;
    QApplication app(argc, argv);
    app.setApplicationName(u"tst_window"_s);
    app.setQuitOnLastWindowClosed(false);
    Lab::onlyFakes();
    TestWindow test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_window.moc"
