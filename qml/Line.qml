// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A setting: its name, a few words about it, and at the right what changes it.
Item {
    id: line
    property string name
    property string about
    default property alias control: right.data
    width: parent.width
    height: Math.max(Theme.px(32), said.height, right.height)
    Column {
        id: said
        anchors { left: parent.left; right: right.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
        spacing: 2
        Text { width: parent.width; wrapMode: Text.Wrap; text: line.name; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13) }
        Words { visible: text !== ""; width: parent.width; text: line.about }
    }
    Row { id: right; anchors { right: parent.right; verticalCenter: parent.verticalCenter } spacing: 8 }
}
