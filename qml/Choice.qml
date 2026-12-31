// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// One of several: a click, the space bar or an arrow shows them all.
Rectangle {
    id: choice
    required property var app
    property string label // for screen readers
    property var items: [] // [{ name, value }], and what Picker knows
    property var value
    readonly property int current: items.findIndex(i => i.value === value)
    property string text: items[current]?.name ?? ""
    signal chosen(var value)
    function ask() { app.choose(choice, items, current, i => { if (items[i].value !== value) chosen(items[i].value); }); }
    implicitWidth: Math.min(Theme.px(240), words.implicitWidth + Theme.px(16) + 34)
    implicitHeight: Theme.px(32)
    radius: 10
    opacity: enabled ? 1 : 0.45
    color: area.containsMouse ? Theme.hover : Theme.action
    border.width: activeFocus ? 2 : 0
    border.color: Theme.accent
    activeFocusOnTab: true
    Accessible.role: Accessible.ComboBox
    Accessible.name: label + ": " + text
    Accessible.onPressAction: ask()
    Keys.onSpacePressed: ask()
    Keys.onReturnPressed: ask()
    Keys.onDownPressed: ask()
    Text { id: words; x: 12; width: parent.width - x - Theme.px(16) - 14; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight; text: choice.text; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13) }
    Glyph { anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } name: "keyboard-arrow-down"; size: Theme.px(16); color: Theme.dim }
    MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; onClicked: choice.ask() }
}
