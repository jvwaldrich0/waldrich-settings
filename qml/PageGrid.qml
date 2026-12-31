// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Pages as cards, as many beside each other as there is room for.
Grid {
    id: grid
    required property var app
    property var pages: []
    property bool brief: false // only the names
    readonly property int least: brief ? Theme.px(170) : Theme.px(270)
    columns: Math.max(1, Math.floor((width + spacing) / (least + spacing)))
    spacing: 8
    Repeater {
        model: grid.pages
        Tile {
            id: tile
            required property var modelData
            width: Math.floor((grid.width - (grid.columns - 1) * grid.spacing) / grid.columns)
            height: grid.brief ? Theme.px(46) : Math.max(Theme.px(64), words.height + 22)
            radius: 14
            label: modelData.name + (modelData.about ? ". " + modelData.about : "")
            onOpened: { grid.app.open(modelData.id); grid.app.shell.enter(); }
            onToggled: opened()
            Icon { id: icon; x: 14; anchors.verticalCenter: parent.verticalCenter; size: grid.brief ? Theme.px(22) : Theme.px(32); name: tile.modelData.icon }
            Column {
                id: words
                anchors { left: icon.right; leftMargin: 12; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                spacing: 2
                Text { width: parent.width; elide: Text.ElideRight; text: tile.modelData.name; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: Font.Medium }
                Text { visible: !grid.brief && text !== ""; width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight; text: tile.modelData.about; textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(11.5) }
            }
        }
    }
}
