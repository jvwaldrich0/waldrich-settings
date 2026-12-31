#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the app and install it for the current user, or remove it.
# Nothing is written outside of the home directory. For the whole system, use cmake --install.
# usage: install.sh [--remove]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); build=$here/build
prefix=$HOME/.local; data=${XDG_DATA_HOME:-$prefix/share}; id=lu.waldrich.Settings
desktop=$data/applications/$id.desktop; icon=$data/icons/hicolor/scalable/apps/$id.svg
bus=$data/dbus-1/services/$id.Search.service; search=$data/krunner/dbusplugins/$id.desktop

refresh() { # the menu and the icons, where these tools exist
    { update-desktop-database -q "$data/applications" || true; kbuildsycoca6 || true; } > /dev/null 2>&1
    if [[ -f $data/icons/hicolor/icon-theme.cache ]]; then gtk-update-icon-cache -qtf "$data/icons/hicolor" 2> /dev/null || true; fi
}

if [[ ${1:-} == --remove ]]; then
    rm -f "$prefix/bin/waldrich-settings" "$desktop" "$icon" "$bus" "$search"
    refresh
    echo "Removed. What you set with it stays as it is."
    exit
fi

cmake -S "$here" -B "$build" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" > /dev/null
cmake --build "$build" -j"${JOBS:-$(nproc)}" --target waldrich-settings > /dev/null
# install replaces the file instead of writing into it, so an open window goes on
install -Dm755 "$build/waldrich-settings" "$prefix/bin/waldrich-settings"
install -Dm644 "$build/$id.desktop" "$desktop"
install -Dm644 "$here/data/icon.svg" "$icon"
install -Dm644 "$build/$id.Search.service" "$bus"
install -Dm644 "$build/krunner/$id.desktop" "$search"
refresh
echo "Installed. It is in the applications menu as Settings."
