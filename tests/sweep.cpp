// SPDX-License-Identifier: GPL-3.0-or-later
// Opens every module of Plasma there is in the real window, one after the other, and says how that went. Nothing is
// changed or applied. It isn't one of the tests, because it depends on what is installed. In a session of its own:
//   WALDRICH_SANDBOX=1 sweep FOLDER [module...]     pictures go to FOLDER
#include "shell.h"

#include <KIconTheme>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QQuickStyle>
#include <QTest>
#include <cstdio>

static QStringList said;
static void hear(QtMsgType type, const QMessageLogContext &, const QString &text)
{
    if (type != QtDebugMsg && type != QtInfoMsg)
        said << text;
}

int main(int argc, char *argv[])
{
    if (!qEnvironmentVariableIsSet("WALDRICH_SANDBOX") || argc < 2)
        return 2;
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    QQuickStyle::setStyle(u"org.kde.desktop"_s);
    qInstallMessageHandler(hear);
    const QDir out(app.arguments().at(1));
    const QStringList only = app.arguments().sliced(2);
    Shell shell({});
    shell.show();
    QTest::qWait(1500);
    const Catalog catalog(app.platformName() == "xcb"_L1 ? u"xcb"_s : u"wayland"_s);
    for (const Page &page : catalog.pages()) {
        if (!page.module.isValid() || (!only.isEmpty() && !only.contains(page.id)))
            continue;
        std::printf("%-32s ", qPrintable(page.id));
        std::fflush(stdout); // which one it was, if it crashes
        said.clear();
        QElapsedTimer clock;
        clock.start();
        shell.open(page.id);
        if (!QTest::qWaitFor([&] { return shell.module(); }, 20000)) {
            std::printf("NEVER THERE\n");
            continue;
        }
        const qint64 took = clock.elapsed();
        const bool atOnce = shell.module()->changed();
        QTest::qWait(1200);
        Module *module = shell.module();
        shell.grab().save(out.filePath(page.id + u".png"_s));
        std::printf("%5lld ms  %s%s%s%s%s%s%s\n", took, module->error().isEmpty() ? "ok" : "ERROR", module->canApply() ? " apply" : "", module->canDefault() ? " defaults" : "", module->admin() ? " ADMIN" : "",
            module->changed() ? " CHANGED" : "", atOnce != module->changed() ? " (changed by itself)" : "", shell.about(page.id).value(u"useful"_s).toBool() ? "" : " not of use here");
        if (!module->error().isEmpty())
            std::printf("    %s\n", qPrintable(module->error()));
        for (const QString &text : std::as_const(said))
            std::printf("    | %s\n", qPrintable(text.left(220)));
        shell.open(Catalog::Quick);
        if (!shell.asking().isEmpty())
            shell.answer(u"discard"_s);
        QTest::qWait(100);
    }
    return 0;
}
