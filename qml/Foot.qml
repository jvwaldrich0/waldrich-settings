// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The buttons below a page whose changes are applied.
Item {
    id: foot
    required property var app
    property bool changed: false
    property bool still: true // nothing is going on
    property bool standard: true
    property bool canApply: true
    property bool canDefault: false
    property bool admin: false
    signal apply
    signal reset
    signal defaults
    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
    height: Theme.px(54)
    Rectangle { width: parent.width - 1; height: 1; color: Theme.line }
    Row {
        anchors { left: parent.left; leftMargin: foot.app.compact ? 16 : 22; verticalCenter: parent.verticalCenter }
        PillButton { visible: foot.canDefault; enabled: foot.still && !foot.standard; text: qsTr("Defaults"); onClicked: foot.defaults() }
    }
    Row {
        visible: foot.canApply
        anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter }
        spacing: 8
        PillButton { enabled: foot.still && foot.changed; text: qsTr("Reset"); onClicked: foot.reset() }
        PillButton { primary: true; enabled: foot.still && foot.changed; glyph: foot.admin ? "shield" : ""; text: qsTr("Apply"); onClicked: foot.apply() }
    }
}
