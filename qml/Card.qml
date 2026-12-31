// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// What belongs together.
Rectangle {
    default property alias content: inside.data
    property alias spacing: inside.spacing
    width: parent.width
    height: inside.height + 32
    radius: 18
    color: Theme.card
    border.color: Theme.edge
    Column { id: inside; x: 16; y: 16; width: parent.width - 32; spacing: 14 }
}
