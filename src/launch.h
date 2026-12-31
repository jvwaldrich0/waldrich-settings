// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <functional>

class QWindow;

// Other programs: found where install.sh of Waldrich puts them too, and started so that their window comes to the front.
namespace Launch
{
QString find(const QString &program); // its path, "" if it isn't there
void withToken(QWindow *from, const std::function<void(const QString &token)> &then); // "" on X11, where nobody needs one
void start(QWindow *from, const QString &program, const QStringList &arguments);
}
