// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Before something is gone: root.ask({ title, text, glyph, does, act }).
Sheet {
    id: sheet
    required property var app
    property var question: ({})
    square: app.shell.filled
    glyph: question.glyph ?? ""
    title: question.title ?? ""
    cardWidth: Theme.px(400)
    first: no
    function done(yes) { open = false; if (yes) question.act(); }
    onAccepted: done(false) // Enter is on Cancel
    onDismissed: done(false)
    Words { width: parent.width; text: sheet.question.text ?? ""; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
    buttons: [
        PillButton { primary: true; text: sheet.question.does ?? ""; onClicked: sheet.done(true) },
        PillButton { id: no; text: qsTr("Cancel"); onClicked: sheet.done(false) }
    ]
}
