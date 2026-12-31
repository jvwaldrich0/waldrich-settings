// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The modules of a group of System Settings.
Item {
    id: page
    required property var app
    readonly property var parts: { app.shell.groups; return app.shell.list(app.info.id); } // again when a module says it is of use
    Head { id: head; app: page.app; width: parent.width }
    Flickable {
        id: body
        anchors { fill: parent; topMargin: head.height; leftMargin: page.app.compact ? 14 : 22; rightMargin: 8; bottomMargin: 2 }
        contentHeight: column.height + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: column
            width: body.width - 14
            spacing: 8
            Repeater {
                model: page.parts
                Column {
                    id: part
                    required property var modelData
                    required property int index
                    width: column.width
                    spacing: 8
                    Text { visible: text !== ""; x: 4; topPadding: part.index ? 10 : 0; text: part.modelData.title; textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(12); font.weight: Font.DemiBold; Accessible.role: Accessible.Heading; Accessible.name: text }
                    PageGrid { width: parent.width; pages: part.modelData.pages; app: page.app }
                }
            }
        }
    }
    Thumb { list: body }
}
