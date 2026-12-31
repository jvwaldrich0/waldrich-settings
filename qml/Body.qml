// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A page of cards below its name, that scrolls.
Item {
    id: page
    required property var app
    default property alias content: column.data
    property alias buttons: head.buttons
    Head { id: head; app: page.app; width: parent.width }
    Flickable {
        id: body
        anchors { fill: parent; topMargin: head.height; leftMargin: page.app.compact ? 14 : 22; rightMargin: 8; bottomMargin: 2 }
        contentHeight: column.height + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        // what gets the keyboard has to be seen
        readonly property Item typing: Window.activeFocusItem
        onTypingChanged: {
            for (let i = typing; i; i = i.parent)
                if (i === column) {
                    const top = typing.mapToItem(column, 0, 0).y;
                    contentY = Math.max(0, Math.min(Math.max(0, contentHeight - height), Math.max(top + typing.height + 16 - height, Math.min(top - 16, contentY))));
                    return;
                }
        }
        Column { id: column; width: body.width - 14; spacing: 10 }
    }
    Thumb { list: body }
}
