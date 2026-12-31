// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The password of a network. It goes from here to NetworkManager, and is gone when the sheet closes.
Sheet {
    id: sheet
    required property var app
    readonly property var prompt: app.network.prompt
    property string name
    property int least: 8
    square: app.shell.filled
    open: prompt.name !== undefined
    onOpenChanged: { box.text = ""; box.secret = true; if (open) { name = prompt.name; least = prompt.minimum; } }
    glyph: "wifi"
    title: name
    subtitle: qsTr("Password of the network")
    cardWidth: Theme.px(400)
    first: box.input
    function join() { if (box.text.length >= least) app.network.join(box.text); }
    onAccepted: join()
    onDismissed: app.network.cancelPrompt()
    Words { visible: sheet.prompt.wrong === true; width: parent.width; text: qsTr("That password was wrong."); color: Theme.danger; Accessible.role: Accessible.AlertMessage; Accessible.name: text }
    TextBox {
        id: box
        width: parent.width
        secret: true
        hint: qsTr("Password")
        room: Theme.px(30)
        input.inputMethodHints: Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        onAccepted: sheet.join()
        GlyphButton { anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } glyph: box.secret ? "visibility" : "visibility-off"; label: box.secret ? qsTr("Show") : qsTr("Hide"); onClicked: box.secret = !box.secret }
    }
    Words { visible: sheet.least > 1 && box.text.length > 0 && box.text.length < sheet.least; width: parent.width; text: qsTr("It has at least %1 characters.").arg(sheet.least) }
    buttons: [
        PillButton { primary: true; enabled: box.text.length >= sheet.least; text: qsTr("Connect"); onClicked: sheet.join() },
        PillButton { text: qsTr("Cancel"); onClicked: sheet.app.network.cancelPrompt() }
    ]
}
