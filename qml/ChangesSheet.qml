// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Before a page with changes is left.
Sheet {
    id: sheet
    required property var app
    square: app.shell.filled
    open: app.asking
    glyph: "tune"
    title: qsTr("Apply the changes?")
    cardWidth: Theme.px(430)
    property string name
    onOpenChanged: if (open) name = app.shell.askingName
    first: apply
    onAccepted: app.shell.answer("apply")
    onDismissed: app.shell.answer("stay")
    Text { width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.12; text: qsTr("There are changes in “%1” that aren't in use yet.").arg(sheet.name); textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(13) }
    buttons: [
        PillButton { id: apply; primary: true; text: qsTr("Apply"); onClicked: sheet.app.shell.answer("apply") },
        PillButton { text: qsTr("Discard"); onClicked: sheet.app.shell.answer("discard") },
        PillButton { text: qsTr("Cancel"); onClicked: sheet.app.shell.answer("stay") }
    ]
}
