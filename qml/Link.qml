// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// To the module of Plasma that has everything.
PillButton {
    required property var app
    required property string page
    property bool needed: true
    visible: needed && app.shell.about(page).id !== undefined
    glyph: "tune"
    onClicked: { app.open(page); app.shell.enter(); }
}
