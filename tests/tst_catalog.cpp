// SPDX-License-Identifier: GPL-3.0-or-later
// The pages that are found, their groups, and what the search finds with which words.
#include "catalog.h"
#include "lab.h"

#include <QTest>

using namespace Qt::StringLiterals;

class TestCatalog : public QObject
{
    Q_OBJECT
    static QStringList ids(const QList<const Page *> &pages)
    {
        QStringList out;
        for (const Page *page : pages)
            out << page->id;
        return out;
    }
    static QStringList found(const Catalog &catalog, const QString &words)
    {
        QStringList out;
        const auto hits = catalog.find(words);
        for (const Hit &hit : hits)
            out << hit.page->id;
        return out;
    }

private Q_SLOTS:
    void groups()
    {
        const Catalog catalog(u"wayland"_s);
        QStringList roots;
        const auto all = catalog.roots();
        for (const Group *one : all)
            roots << one->id;
        QCOMPARE(roots, QStringList({u"input"_s, u"system"_s, Catalog::Other})); // by weight, without those that have no page
        QCOMPARE(ids(catalog.in(u"display"_s)), QStringList({u"kcm_kscreen"_s, u"kcm_broken"_s, u"kcm_splashscreen"_s}));
        QCOMPARE(ids(catalog.in(Catalog::Other)), QStringList{u"kcm_lost"_s}); // nothing gets lost
        QCOMPARE(catalog.path(*catalog.page(u"kcm_smserver"_s)), u"System › Session"_s);
        QCOMPARE(catalog.root(u"display"_s), u"input"_s);
        QCOMPARE(catalog.root(u"round"_s), Catalog::Other); // ends
        QStringList front;
        for (qsizetype i = 0; i < 9; ++i)
            front << catalog.pages()[i].id;
        QCOMPARE(front, QStringList({u"quick"_s, u"wifi"_s, u"bluetooth"_s, u"displays"_s, u"power"_s, u"keyboard"_s, u"mouse"_s, u"tablet"_s, u"kcm_kscreen"_s}));
    }
    void platforms()
    {
        QVERIFY(!Catalog(u"wayland"_s).page(u"kcm_onlyx11"_s));
        QVERIFY(Catalog(u"xcb"_s).page(u"kcm_onlyx11"_s));
        QVERIFY(!Catalog(u"wayland"_s).page(u"kcm_phone"_s));
        qputenv("PLASMA_PLATFORM", "phone:handset");
        QVERIFY(Catalog(u"wayland"_s).page(u"kcm_phone"_s));
        qunsetenv("PLASMA_PLATFORM");
    }
    void names()
    {
        const Catalog catalog(u"wayland"_s);
        for (const QString &name : {u"kscreen"_s, u"kcm_kscreen"_s, u"kcm_kscreen.desktop"_s, u" kscreen "_s})
            QCOMPARE(catalog.resolve(name), u"kcm_kscreen"_s);
        QCOMPARE(catalog.resolve(u"input"_s), u"input"_s);
        QCOMPARE(catalog.resolve(u"quick"_s), u"quick"_s);
        QCOMPARE(catalog.resolve(u"power"_s), u"power"_s);
        for (const QString &name : {u"display"_s, u"empty"_s, u"../x"_s, QString()}) // parts of a group have no page
            QCOMPARE(catalog.resolve(name), QString());
    }
    void search_data()
    {
        QTest::addColumn<QString>("words");
        QTest::addColumn<QString>("first");
        const std::pair<const char16_t *, const char16_t *> all[] = {
            {u"Display Configuration", u"kcm_kscreen"}, {u"disp", u"displays"}, {u"config disp", u"kcm_kscreen"}, {u"monitor", u"displays"}, // names and what it contains
            {u"RESOLUTION", u"displays"}, {u"tela", u"displays"}, {u"pantalla", u"displays"}, // other words, also when another page has it in its name
            {u"resolução", u"displays"}, {u"resolucao", u"displays"}, {u"segunda tela", u"displays"}, {u"exibicao", u"kcm_kscreen"},
            {u"apresentação", u"kcm_splashscreen"}, {u"logout", u"kcm_smserver"}, {u"encerrar", u"kcm_smserver"}, {u"cerrar sesion", u"kcm_smserver"},
            {u"papel de parede", u"quick"}, {u"modo escuro", u"quick"}, {u"modo oscuro", u"quick"}, {u"island", u"quick"}, {u"wi-fi", u"wifi"}, {u"senha do wifi", u"wifi"}, {u"compartir wifi", u"wifi"}, {u"fone de ouvido", u"bluetooth"}, {u"abnt2", u"keyboard"}, {u"num lock", u"keyboard"}, {u"zurdo", u"mouse"}, {u"rolagem", u"mouse"}, {u"wacom", u"tablet"}, {u"bateria", u"power"}, {u"sleep", u"power"}, {u"tapa", u"power"}, {u"luz noturna", u"displays"}, {u"  dark   mode ", u"quick"}};
        for (const auto &[words, first] : all)
            QTest::newRow(QString::fromUtf16(words).toUtf8()) << QString::fromUtf16(words) << QString::fromUtf16(first);
    }
    void search()
    {
        QFETCH(QString, words);
        QTEST(found(Catalog(u"wayland"_s), words).value(0), "first");
    }
    void nothing()
    {
        const Catalog catalog(u"wayland"_s);
        for (const QString &words : {u""_s, u"  "_s, u"xyzzy"_s, u"monitor xyzzy"_s, u"["_s})
            QCOMPARE(found(catalog, words), QStringList());
    }
    void folded()
    {
        QCOMPARE(Catalog::fold(u" Ação  Wi-Fi Ñandú "_s), u"acao wi fi nandu"_s);
    }
    void platformFromOutside()
    {
        qunsetenv("WAYLAND_DISPLAY");
        qputenv("DISPLAY", ":9");
        qputenv("XDG_SESSION_TYPE", "x11");
        QCOMPARE(Catalog::platform(), u"xcb"_s);
        qputenv("XDG_SESSION_TYPE", "wayland");
        QCOMPARE(Catalog::platform(), u"wayland"_s);
        qunsetenv("XDG_SESSION_TYPE");
        QCOMPARE(Catalog::platform(), u"xcb"_s);
    }
};

int main(int argc, char *argv[])
{
    const Lab lab;
    QCoreApplication app(argc, argv);
    Lab::onlyFakes();
    TestCatalog test;
    return QTest::qExec(&test, argc, argv);
}

#include "tst_catalog.moc"
