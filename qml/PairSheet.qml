// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// What pairing wants to know.
Sheet {
    id: sheet
    required property var app
    readonly property var prompt: app.bluetooth.prompt
    readonly property bool types: last.kind === "pin" || last.kind === "passkey"
    property var last: ({}) // stays while it fades out
    onPromptChanged: if (prompt.kind) { last = prompt; box.text = ""; }
    square: app.shell.filled
    open: prompt.kind !== undefined
    glyph: "bluetooth"
    title: last.name ?? ""
    cardWidth: Theme.px(400)
    first: types ? box.input : last.kind === "confirm" ? yes : no
    function answer() { if (last.kind !== "show" && (!types || box.text !== "")) app.bluetooth.answer(true, box.text); }
    onAccepted: answer()
    onDismissed: app.bluetooth.cancelPairing()
    Words {
        width: parent.width
        color: Theme.text
        font.pixelSize: Theme.px(13)
        text: sheet.last.kind === "confirm" ? qsTr("Does the device show this number too?") : sheet.last.kind === "show" ? qsTr("Type this on the device, and Enter there:") : qsTr("Type the code of the device. It is on it or in its manual, often 0000 or 1234.")
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text + " " + (sheet.last.code ?? "")
    }
    Text { visible: !sheet.types; width: parent.width; horizontalAlignment: Text.AlignHCenter; text: sheet.last.code ?? ""; textFormat: Text.PlainText; color: Theme.text; font { pixelSize: Theme.px(34); letterSpacing: 4; weight: Font.DemiBold; features: ({ "tnum": 1 }) } }
    TextBox { id: box; visible: sheet.types; width: parent.width; hint: qsTr("Code"); onAccepted: sheet.answer() }
    buttons: [
        PillButton { id: yes; visible: sheet.last.kind !== "show"; primary: true; enabled: !sheet.types || box.text !== ""; text: sheet.last.kind === "confirm" ? qsTr("Yes, the same") : qsTr("Pair"); onClicked: sheet.answer() },
        PillButton { id: no; text: sheet.last.kind === "confirm" ? qsTr("No") : qsTr("Cancel"); onClicked: sheet.app.bluetooth.cancelPairing() }
    ]
}
