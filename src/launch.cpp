// SPDX-License-Identifier: GPL-3.0-or-later
#include "launch.h"

#include <KWaylandExtras>
#include <KWindowSystem>
#include <QCoreApplication>
#include <QDir>
#include <QFuture>
#include <QProcess>
#include <QStandardPaths>
#include <QWindow>

using namespace Qt::StringLiterals;

QString Launch::find(const QString &program)
{
    const QString path = QStandardPaths::findExecutable(program);
    return path.isEmpty() ? QStandardPaths::findExecutable(program, {QDir::homePath() + u"/.local/bin"_s}) : path;
}

void Launch::withToken(QWindow *from, const std::function<void(const QString &)> &then)
{
    if (!from || !KWindowSystem::isPlatformWayland()) {
        then({});
        return;
    }
    KWaylandExtras::xdgActivationToken(from, QStringLiteral(APP_ID)).then(qApp, then);
}

void Launch::start(QWindow *from, const QString &program, const QStringList &arguments)
{
    withToken(from, [=](const QString &token) {
        QProcess app;
        app.setProgram(program);
        app.setArguments(arguments);
        app.setStandardOutputFile(QProcess::nullDevice());
        app.setStandardErrorFile(QProcess::nullDevice());
        if (!token.isEmpty()) {
            auto environment = QProcessEnvironment::systemEnvironment();
            environment.insert(u"XDG_ACTIVATION_TOKEN"_s, token);
            app.setProcessEnvironment(environment);
        }
        app.startDetached();
    });
}
