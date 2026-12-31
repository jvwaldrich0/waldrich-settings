// SPDX-License-Identifier: GPL-3.0-or-later
// waldrich-settings --screens over the invented screens of invented.h. KScreen only takes them this way.
#include "keeper.h"

#include <kscreen/backendmanager_p.h>

int main(int argc, char *argv[])
{
    if (qgetenv("KSCREEN_BACKEND") != "Fake" || !qEnvironmentVariableIsSet("TEST_DATA")) // never the real ones
        return 2;
    KScreen::BackendManager::instance()->setBackendArgs({{QStringLiteral("TEST_DATA"), qEnvironmentVariable("TEST_DATA")}});
    return Keeper::run(argc, argv);
}
