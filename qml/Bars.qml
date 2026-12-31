// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// How well a network is heard, 0 to 100.
Item {
    id: bars
    property int strength: 0
    property bool locked: false
    anchors.fill: parent
    Repeater {
        model: 4
        Rectangle {
            required property int index
            x: index * (width + 2)
            width: Theme.px(3.5)
            height: Theme.px(5) + index * Theme.px(3.5)
            y: parent.height - height - 3
            radius: 1.5
            color: bars.strength > index * 25 ? Theme.text : Theme.faint
            opacity: bars.strength > index * 25 ? 1 : 0.5
        }
    }
    Glyph { visible: bars.locked; x: -2; y: 0; name: "lock"; size: Theme.px(11); color: Theme.dim }
}
