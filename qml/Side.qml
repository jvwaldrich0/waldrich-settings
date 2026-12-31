// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The list of the pages, or what the search found.
Item {
    id: side
    required property var app
    property alias search: box.text
    readonly property bool searching: search.trim() !== ""
    readonly property var found: searching ? app.shell.find(search) : []
    readonly property var groups: app.shell.groups
    readonly property var front: { app.shell.groups; return ["quick", "wifi", "bluetooth", "displays", "power", "keyboard", "mouse", "tablet"].map(id => app.shell.about(id)).filter(p => p.useful); }
    readonly property var rows: searching ? found : [...front, { title: qsTr("Advanced") }, ...groups]
    readonly property string here: app.info.root || app.info.id

    property bool keys: false // the keyboard is used: it shows where it is
    function find() { box.input.forceActiveFocus(); }
    function focusList() { list.forceActiveFocus(); }
    function home() { list.currentIndex = searching ? 0 : Math.max(0, rows.findIndex(r => r.id === here)); }
    function move(by) {
        keys = true;
        let i = list.currentIndex + by;
        while (rows[i]?.title)
            i += by;
        if (i >= 0 && i < rows.length)
            list.currentIndex = i;
    }
    function open(index) {
        const row = rows[index];
        if (!row?.id)
            return;
        app.open(row.id);
        if (row.module)
            app.shell.enter();
        else
            focusList();
    }
    onRowsChanged: home()
    onHereChanged: home()

    TextBox {
        id: box
        x: 12
        width: parent.width - 24
        height: Theme.px(34)
        radius: height / 2
        hint: qsTr("Search")
        room: searching ? Theme.px(20) : 0
        readonly property bool searching: side.searching
        onAccepted: side.open(list.currentIndex)
        input.leftPadding: Theme.px(22)
        input.Keys.onDownPressed: side.move(1)
        input.Keys.onUpPressed: side.move(-1)
        input.Keys.onEscapePressed: { side.search = ""; side.focusList(); }
        Glyph { x: 11; anchors.verticalCenter: parent.verticalCenter; name: "search"; size: Theme.px(16); color: Theme.dim }
        GlyphButton { visible: box.searching; anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter } glyph: "close"; size: Theme.px(14); label: qsTr("Clear"); onClicked: { side.search = ""; side.find(); } }
    }
    ListView {
        id: list
        anchors { fill: parent; topMargin: Theme.px(34) + 10; leftMargin: 9; rightMargin: 8; bottomMargin: 8 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        activeFocusOnTab: true
        model: side.rows
        spacing: 2
        highlightMoveDuration: 0
        Accessible.role: Accessible.List
        Accessible.name: side.searching ? qsTr("Results") : qsTr("Pages")
        Keys.onUpPressed: side.move(-1)
        Keys.onDownPressed: side.move(1)
        Keys.onReturnPressed: side.open(currentIndex)
        Keys.onEnterPressed: side.open(currentIndex)
        Keys.onSpacePressed: side.open(currentIndex)
        Keys.onRightPressed: side.open(currentIndex)
        Keys.onEscapePressed: side.search = ""
        Keys.onPressed: event => { // typing searches
            side.keys = true;
            if (event.text.trim() !== "" && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
                side.search = event.text;
                box.input.forceActiveFocus();
                box.input.deselect();
                box.input.cursorPosition = 1;
                event.accepted = true;
            }
        }
        delegate: Item {
            id: row
            required property int index
            required property var modelData
            readonly property bool heading: modelData.title !== undefined
            readonly property bool on: !side.searching && modelData.id === side.here
            readonly property bool current: ListView.isCurrentItem && (list.activeFocus || box.input.activeFocus)
            width: ListView.view.width
            height: heading ? Theme.px(36) : side.searching ? Theme.px(46) : Theme.px(34)
            Text {
                visible: row.heading
                x: 11
                anchors { bottom: parent.bottom; bottomMargin: 6 }
                text: row.modelData.title ?? ""
                color: Theme.dim
                font.pixelSize: Theme.px(11)
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Rectangle {
                visible: !row.heading
                anchors.fill: parent
                radius: 11
                color: row.on || (side.searching && row.current) ? Qt.alpha(Theme.accent, Theme.dark ? 0.24 : 0.16) : over.containsMouse ? Theme.hover : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.quick } }
                border.width: row.current && side.keys && list.activeFocus ? 2 : 0
                border.color: Theme.accent
                Accessible.role: Accessible.ListItem
                Accessible.name: (row.modelData.name ?? "") + (row.modelData.path && side.searching ? ", " + row.modelData.path : "")
                Accessible.selected: row.on
                Accessible.focused: row.current
                Accessible.onPressAction: side.open(row.index)
                Icon { id: icon; x: 9; anchors.verticalCenter: parent.verticalCenter; size: Theme.px(20); name: row.modelData.icon ?? "" }
                Column {
                    anchors { left: icon.right; leftMargin: 10; right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    Text { width: parent.width; elide: Text.ElideRight; text: row.modelData.name ?? ""; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: row.on ? Font.DemiBold : Font.Normal }
                    Text { visible: side.searching && text !== ""; width: parent.width; elide: Text.ElideRight; text: row.modelData.path ?? ""; textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(11) }
                }
                MouseArea { id: over; anchors.fill: parent; hoverEnabled: true; onClicked: { side.keys = false; list.currentIndex = row.index; side.open(row.index); } }
            }
        }
    }
    Thumb { list: list }
    Text {
        visible: side.searching && side.found.length === 0
        x: 20
        y: Theme.px(34) + 26
        width: parent.width - 40
        wrapMode: Text.Wrap
        text: qsTr("Nothing found for “%1”").arg(side.search.trim())
        textFormat: Text.PlainText
        color: Theme.dim
        font.pixelSize: Theme.px(12)
        Accessible.role: Accessible.AlertMessage
        Accessible.name: text
    }
}
