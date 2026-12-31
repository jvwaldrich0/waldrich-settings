// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// After the screens changed. Who sees nothing any more only has to wait.
Sheet {
    id: sheet
    required property var app
    readonly property int seconds: app.screens.asking
    property int last: 0 // stays while it fades out
    onSecondsChanged: if (seconds > 0) last = seconds
    square: app.shell.filled
    open: seconds > 0
    glyph: "monitor"
    title: qsTr("Keep it like this?")
    cardWidth: Theme.px(430)
    first: back
    onAccepted: app.screens.back()
    onDismissed: app.screens.back()
    Text { width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.12; text: qsTr("Without an answer, the screens go back to how they were in %1 s.").arg(sheet.last); color: Theme.dim; font.pixelSize: Theme.px(13); Accessible.role: Accessible.AlertMessage; Accessible.name: text }
    buttons: [
        PillButton { primary: true; text: qsTr("Keep"); onClicked: sheet.app.screens.keep() },
        PillButton { id: back; text: qsTr("Go back"); onClicked: sheet.app.screens.back() }
    ]
}
