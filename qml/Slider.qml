// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// From a little to a lot, in steps: what it is set to when it is let go.
Item {
    id: slider
    property string label // for screen readers
    property real value: 0 // 0 to 1
    property int steps: 20
    property string from
    property string to
    property bool dragged: false
    property real shown: value // under the finger it is ahead
    signal moved(real value)
    onValueChanged: if (!dragged) shown = value
    function snap(v) { return Math.round(Math.max(0, Math.min(1, v)) * steps) / steps; }
    function step(by) { const next = Math.max(0, Math.min(1, snap(shown) + by / steps)); shown = next; moved(next); }
    implicitWidth: Theme.px(230)
    implicitHeight: Theme.px(from || to ? 38 : 26)
    opacity: enabled ? 1 : 0.45
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: label
    Accessible.onIncreaseAction: step(1)
    Accessible.onDecreaseAction: step(-1)
    Keys.onLeftPressed: step(-1)
    Keys.onRightPressed: step(1)
    Rectangle {
        id: rail
        x: 9
        y: Theme.px(13) - 2
        width: parent.width - 18
        height: 4
        radius: 2
        color: Theme.track
        Rectangle { width: parent.width * slider.shown; height: 4; radius: 2; color: Theme.accent }
    }
    Rectangle {
        x: rail.x + rail.width * slider.shown - 9
        y: Theme.px(13) - 9
        width: 18
        height: 18
        radius: 9
        color: "#ffffff"
        border.width: slider.activeFocus ? 2 : 1
        border.color: slider.activeFocus ? Theme.accent : Qt.rgba(0, 0, 0, 0.22)
    }
    Text { anchors { left: parent.left; bottom: parent.bottom } text: slider.from; color: Theme.faint; font.pixelSize: Theme.px(10) }
    Text { anchors { right: parent.right; bottom: parent.bottom } text: slider.to; color: Theme.faint; font.pixelSize: Theme.px(10) }
    MouseArea {
        anchors.fill: parent
        preventStealing: true
        function at(mouse) { slider.shown = slider.snap((mouse.x - rail.x) / rail.width); }
        onPressed: mouse => { slider.forceActiveFocus(); slider.dragged = true; at(mouse); }
        onPositionChanged: mouse => at(mouse)
        onReleased: { slider.dragged = false; if (slider.shown !== slider.snap(slider.value)) slider.moved(slider.shown); }
        onCanceled: { slider.dragged = false; slider.shown = slider.value; }
    }
}
