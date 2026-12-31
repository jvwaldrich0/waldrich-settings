// SPDX-License-Identifier: GPL-3.0-or-later
#include "finder.h"
#include "keeper.h"
#include "shell.h"

#include <KIconTheme>
#include <QApplication>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QIcon>
#include <QLocale>
#include <QQuickStyle>
#include <QTranslator>
#include <cstdio>

static const QString Service = QStringLiteral(APP_ID), Path = u"/Settings"_s, Interface = QStringLiteral(APP_ID);

// What a second start asks of the one that runs
class Remote : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", APP_ID)

public:
    explicit Remote(Shell *shell)
        : m_shell(shell)
    {
    }

public Q_SLOTS:
    Q_SCRIPTABLE void Open(const QString &page, const QString &token)
    {
        // answered at once: a page can take a moment
        QMetaObject::invokeMethod(m_shell, [shell = m_shell, page, token] { shell->come(page, token); }, Qt::QueuedConnection);
    }

private:
    Shell *const m_shell;
};

static bool handedOver(const QString &page, const QString &token)
{
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || !bus.interface()->isServiceRegistered(Service))
        return false;
    auto message = QDBusMessage::createMethodCall(Service, Path, Interface, u"Open"_s);
    message << page << token;
    message.setAutoStartService(false);
    return bus.call(message, QDBus::Block, 5000).type() == QDBusMessage::ReplyMessage;
}

struct Words { // of the interface
    QTranslator translator;
    Words()
    {
        if (translator.load(QLocale(), u"waldrich-settings"_s, u"_"_s, u":/i18n"_s))
            QCoreApplication::installTranslator(&translator);
    }
};

// waldrich-settings --service: answers the search of the desktop, without a window. The bus starts it.
static int serve(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName(u"waldrich-settings"_s);
    const Words words;
    Finder finder;
    return Answers(&finder, QStringLiteral(APP_ID)).serve(Service + u".Search"_s);
}

int main(int argc, char *argv[])
{
    if (argc == 2 && !qstrcmp(argv[1], "--service"))
        return serve(argc, argv);
    if (argc >= 2 && !qstrcmp(argv[1], "--screens"))
        return Keeper::run(argc, argv);

    const QString token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN", qEnvironmentVariable("DESKTOP_STARTUP_ID"));
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts); // the window and the modules draw into the same one
    KIconTheme::initTheme();
    QApplication app(argc, argv);
    if (!qEnvironmentVariableIsSet("QT_QUICK_CONTROLS_STYLE")) // the modules are made for it
        QQuickStyle::setStyle(u"org.kde.desktop"_s);
    app.setOrganizationName(u"waldrich-settings"_s);
    app.setApplicationName(u"waldrich-settings"_s);
    app.setApplicationVersion(QStringLiteral(APP_VERSION));
    app.setDesktopFileName(QStringLiteral(APP_ID));
    const Words words;
    app.setApplicationDisplayName(u"Settings"_s);
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral(APP_ID), QIcon(u":/icon.svg"_s)));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption list(u"list"_s, QCoreApplication::translate("main", "Print the pages there are and leave"));
    parser.addOption(list);
    parser.addPositionalArgument(u"page"_s, QCoreApplication::translate("main", "The page to open, such as quick, kscreen or kcm_kscreen"), u"[page]"_s);
    parser.process(app);
    const QString page = parser.positionalArguments().value(0);

    if (parser.isSet(list)) {
        const Catalog catalog(app.platformName() == "xcb"_L1 ? u"xcb"_s : u"wayland"_s);
        for (const Page &one : catalog.pages())
            std::printf("%-36s %s\n", qPrintable(one.id), qPrintable(one.name));
        return 0;
    }
    if (handedOver(page, token))
        return 0;

    Shell shell(page);
    Remote remote(&shell);
    auto bus = QDBusConnection::sessionBus();
    bus.registerObject(Path, &remote, QDBusConnection::ExportScriptableSlots);
    // of two starts at the same time, one gets the name, and the other hands its page over
    if (bus.isConnected() && !bus.registerService(Service) && handedOver(page, token))
        return 0;
    if (shell.face()->status() == QQuickWidget::Error)
        return 1;
    shell.setWindowTitle(app.applicationDisplayName());
    shell.show();
    return app.exec();
}

#include "main.moc"
