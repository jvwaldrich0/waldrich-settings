// SPDX-License-Identifier: GPL-3.0-or-later
// The invented laptop of fakes.h and nearby.h as a program, for a look at the pages with the real modules of Plasma. Not a test, and never on
// the system bus of the computer: it wants WALDRICH_SANDBOX and a bus somewhere else. "standin desktop" has no battery and no lid.
#include "fakes.h"
#include "nearby.h"

#include <QCoreApplication>
#include <QTextStream>

class Login : public QObject // logind: everything can be done, and nothing is
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.login1.Manager")

public Q_SLOTS:
    QString CanSuspend() { return QStringLiteral("yes"); }
    QString CanHibernate() { return QStringLiteral("yes"); }
    QString CanHybridSleep() { return QStringLiteral("no"); }
    QString CanSuspendThenHibernate() { return QStringLiteral("yes"); }
    QString CanPowerOff() { return QStringLiteral("yes"); }
    QString CanReboot() { return QStringLiteral("yes"); }
    void Suspend(bool) { say("Suspend"); }
    void Hibernate(bool) { say("Hibernate"); }
    void PowerOff(bool) { say("PowerOff"); }

private:
    static void say(const char *what) { QTextStream(stdout) << "ASKED " << what << Qt::endl; }
};

int main(int argc, char **argv)
{
    const QByteArray bus = qgetenv("DBUS_SYSTEM_BUS_ADDRESS");
    if (!qEnvironmentVariableIsSet("WALDRICH_SANDBOX") || bus.isEmpty() || bus.contains("/run/dbus") || bus.contains("/var/run"))
        return 2;
    QCoreApplication app(argc, argv);
    FakeSystem system;
    if (argc > 1 && !qstrcmp(argv[1], "desktop")) // no battery and no lid
        system.power.lid = system.power.battery = false;
    Login login;
    if (!system.start() || !QDBusConnection::systemBus().registerObject(QStringLiteral("/org/freedesktop/login1"), &login, QDBusConnection::ExportAllSlots)
        || !QDBusConnection::systemBus().registerService(QStringLiteral("org.freedesktop.login1")))
        return 1;
    if (!system.power.lid)
        system.power.devices.clear();
    Nearby::System around;
    around.byItself = true;
    around.prop(Nearby::nm("ap3"), Nearby::Nm + QStringLiteral(".AccessPoint"))[QStringLiteral("Ssid")] = QByteArray("Café Azul");
    Nearby::Input input;
    // its KWin has a name of its own, the real one of the session is there too: SWEEP_KWIN of sweep.cpp
    if (!around.start() || !input.start(QStringLiteral("lu.waldrich.StandIn.KWin")))
        return 1;
    around.state(around.begin(Nearby::nm("s/home"), Nearby::nm("wifi")), 2);
    if (qEnvironmentVariableIsSet("STANDIN_PASSKEY"))
        around.question = QStringLiteral("show");
    QTextStream(stdout) << "ready" << Qt::endl;
    return QCoreApplication::exec();
}

#include "standin.moc"
