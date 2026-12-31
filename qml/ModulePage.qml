// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Around a module of Plasma: its name above, its buttons below. The module itself is a widget over the place in between.
Item {
    id: page
    required property var app
    readonly property var module: app.shell.module
    readonly property bool failed: module !== null && module.error !== ""
    readonly property bool acts: module !== null && (module.canApply || module.canDefault)
    readonly property bool still: module !== null && !module.busy

    Head {
        id: head
        app: page.app
        back: true
        width: parent.width
        buttons: GlyphButton { visible: page.app.shell.canOwnWindow(); glyph: "open-in-new"; label: qsTr("In a window of its own"); onClicked: page.app.shell.ownWindow(page.app.info.id) }
    }
    Item {
        id: room
        anchors { fill: parent; topMargin: head.height; leftMargin: page.app.compact ? 1 : 0; rightMargin: 1; bottomMargin: page.acts ? foot.height : 12 }
        function tell() { page.app.shell.place(page.app.sideWidth + x, y, width, height); }
        onWidthChanged: tell()
        onHeightChanged: tell()
        onXChanged: tell()
        onYChanged: tell()
        Component.onCompleted: tell()
        Connections { target: page.app; function onSideWidthChanged() { room.tell(); } }

        Image { visible: page.app.asking; anchors.fill: parent; fillMode: Image.Stretch; cache: false; source: page.app.shell.asking }
        Text {
            visible: wait.over && page.module === null
            anchors.centerIn: parent
            text: qsTr("Opening…")
            color: Theme.dim
            font.pixelSize: Theme.px(13)
            Timer { id: wait; property bool over: false; interval: 250; running: page.module === null; onTriggered: over = true }
        }
        Column {
            visible: page.failed
            anchors.centerIn: parent
            width: Math.min(Theme.px(380), parent.width - 40)
            spacing: 12
            Glyph { anchors.horizontalCenter: parent.horizontalCenter; size: Theme.px(40); name: "error"; color: Theme.faint }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: qsTr("This page of Plasma can't be shown here."); color: Theme.text; font.pixelSize: Theme.px(14); Accessible.role: Accessible.AlertMessage; Accessible.name: text }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: page.module?.error ?? ""; textFormat: Text.PlainText; color: Theme.dim; font.pixelSize: Theme.px(12) }
            PillButton { visible: page.app.shell.canOwnWindow(); anchors.horizontalCenter: parent.horizontalCenter; primary: true; glyph: "open-in-new"; text: qsTr("Open in a window of its own"); onClicked: page.app.shell.ownWindow(page.app.info.id) }
        }
    }
    Foot {
        id: foot
        app: page.app
        visible: page.acts
        still: page.still
        changed: page.module?.changed ?? false
        standard: page.module?.standard ?? true
        canApply: page.module?.canApply ?? false
        canDefault: page.module?.canDefault ?? false
        admin: page.module?.admin ?? false
        onApply: page.module.apply()
        onReset: page.module.reset()
        onDefaults: page.module.defaults()
    }
}
