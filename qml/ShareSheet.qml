// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A network for somebody else: a picture for the camera of a phone, and the password to read out.
Sheet {
    id: sheet
    required property var app
    readonly property var shared: app.network.shared
    property bool plain: false
    property bool seen: false
    property string name
    square: app.shell.filled
    open: shared.name !== undefined
    onOpenChanged: { seen = false; if (open) name = shared.name; }
    glyph: "qr-code"
    title: name
    subtitle: qsTr("Point the camera of a phone at it to connect")
    cardWidth: Theme.px(360)
    first: done
    onAccepted: app.network.endShare()
    onDismissed: app.network.endShare()
    Item {
        width: parent.width
        height: Theme.px(240)
        Rectangle { // light in the dark look too, or cameras don't read it
            anchors.centerIn: parent
            width: Theme.px(236)
            height: width
            radius: 14
            color: "#ffffff"
            border.color: Theme.line
            Image { visible: sheet.shared.picture !== undefined; anchors { fill: parent; margins: 14 } cache: false; smooth: false; fillMode: Image.PreserveAspectFit; source: sheet.shared.picture !== undefined ? "image://code/" + sheet.shared.picture : ""; Accessible.role: Accessible.Graphic; Accessible.name: qsTr("QR code of the network") }
            Text { visible: sheet.shared.waiting === true; anchors.centerIn: parent; width: parent.width - 30; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter; text: qsTr("Asking the system for the password…"); color: "#444444"; font.pixelSize: Theme.px(12) }
        }
    }
    Line {
        visible: sheet.shared.password !== undefined && !sheet.shared.plain
        name: sheet.seen ? sheet.shared.password ?? "" : "••••••••••"
        GlyphButton { glyph: sheet.seen ? "visibility-off" : "visibility"; label: sheet.seen ? qsTr("Hide the password") : qsTr("Show the password"); onClicked: sheet.seen = !sheet.seen }
    }
    Words { visible: sheet.shared.plain === true; width: parent.width; text: qsTr("This network has no password.") }
    buttons: PillButton { id: done; primary: true; text: qsTr("Done"); onClicked: sheet.app.network.endShare() }
}
