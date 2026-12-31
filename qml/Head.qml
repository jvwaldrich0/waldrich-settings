// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The name of a page, the way back and what else there is at the top.
Item {
    id: head
    required property var app
    property bool back: false
    property alias buttons: row.data
    readonly property int start: app.compact ? 76 : 24
    readonly property bool low: app.info.titled === true // the module says its name
    height: Theme.px(low ? 46 : 56)
    GlyphButton {
        id: button
        visible: head.back || head.app.compact
        x: head.start - 6
        anchors.verticalCenter: parent.verticalCenter
        glyph: "chevron-left"
        size: Theme.px(20)
        label: head.back ? qsTr("Back") : qsTr("Pages")
        onClicked: {
            if (head.back) {
                head.app.shell.back();
                return;
            }
            head.app.listed = true;
        }
    }
    Column {
        anchors { left: parent.left; leftMargin: head.start + (button.visible ? Theme.px(28) : 0); right: row.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
        Text { width: parent.width; elide: Text.ElideRight; visible: !head.low; text: head.app.info.name ?? ""; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(17); font.weight: Font.DemiBold; Accessible.role: Accessible.Heading; Accessible.name: text }
        Text { width: parent.width; visible: text !== "" && head.back; elide: Text.ElideRight; text: head.app.info.path ?? ""; textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(head.low ? 13 : 11) }
    }
    Row { id: row; anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter } spacing: 4 }
}
