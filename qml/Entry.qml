// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A network or a device in a list: a click connects it or lets it go, and at its right is the rest.
Rectangle {
    id: entry
    property string name
    property string about
    property bool on: false // connected
    property bool busy: false
    property bool bad: false // the last try didn't work
    property bool more: false // there is a menu
    property string does // what a click does
    default property alias mark: left.data
    property alias extra: right.data
    signal opened
    signal menu(Item button)
    width: parent.width
    height: Theme.px(48)
    radius: 12
    color: area.containsMouse ? Theme.hover : on ? Qt.alpha(Theme.accent, Theme.dark ? 0.18 : 0.1) : "transparent"
    border.width: activeFocus ? 2 : 0
    border.color: Theme.accent
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: name + (about ? ", " + about : "")
    Accessible.description: does
    Accessible.onPressAction: opened()
    Keys.onReturnPressed: opened()
    Keys.onSpacePressed: opened()
    Keys.onMenuPressed: if (more) menu(dots)
    Keys.onUpPressed: nextItemInFocusChain(false).forceActiveFocus()
    Keys.onDownPressed: nextItemInFocusChain(true).forceActiveFocus()
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: entry.opened() }
    Item { id: left; x: 12; width: Theme.px(24); height: Theme.px(24); anchors.verticalCenter: parent.verticalCenter }
    Column {
        anchors { left: left.right; leftMargin: 12; right: right.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
        Text { width: parent.width; elide: Text.ElideRight; text: entry.name; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: entry.on ? Font.DemiBold : Font.Normal }
        Text { visible: text !== ""; width: parent.width; elide: Text.ElideRight; text: entry.about; textFormat: Text.PlainText; color: entry.bad ? Theme.danger : Theme.dim; font.pixelSize: Theme.px(11) }
    }
    Row {
        id: right
        anchors { right: parent.right; rightMargin: entry.more ? 12 + Theme.px(28) : 12; verticalCenter: parent.verticalCenter }
        spacing: 8
    }
    GlyphButton { id: dots; visible: entry.more; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } glyph: "more-horiz"; label: qsTr("More"); onClicked: entry.menu(dots) }
}
