// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

Item {
    id: root
    required property var shell // Shell, the window
    required property var quick // Quick
    required property var screens // Screens
    required property var power // Power
    required property var network // Network
    required property var bluetooth // Bluetooth
    required property var keyboard // Keyboard
    required property var pointers // Pointers
    readonly property bool covered: asking || confirm.open || picker.open || password.open || share.open || pair.open || question.open // something lies over the pages
    readonly property var info: shell.info
    readonly property bool compact: width < Theme.px(720) // the list, or the page
    property bool listed: true // in the compact one: which of the two
    readonly property int sideWidth: compact ? 0 : Theme.px(236)
    readonly property bool asking: shell.asking.toString() !== ""

    Binding { target: Theme; property: "strong"; value: root.quick.highContrast }

    Binding { target: root.shell; property: "covered"; value: root.compact && root.listed }

    function open(id) {
        listed = false;
        side.search = "";
        shell.open(id);
    }
    // A list to choose from, below the button that opens it
    function choose(button, items, current, done, middle) {
        const at = button.mapToItem(root, 0, button.height + 4);
        picker.from = button;
        picker.show(items, current, done, middle ? undefined : Qt.point(at.x, at.y));
    }
    function ask(what) { question.question = what; question.open = true; }
    // What can be done with something: [{ name, glyph, act }]
    function menu(button, items) { choose(button, items, -1, i => items[i].act()); }
    function toast(text, glyph) { note.show(text, glyph); }

    Connections {
        target: root.shell
        function onFailed(text) { root.toast(text, "error"); }
        function onSearchAsked() { root.listed = true; side.find(); }
        function onMoreAsked(page) { root.open(page); }
        function onSideAsked() { root.listed = true; side.focusList(); }
        function onPageChanged() {
            root.listed = false;
            turn.restart();
        }
    }
    Component.onCompleted: { listed = false; side.focusList(); }

    Rectangle {
        anchors.fill: parent
        radius: root.shell.filled ? 0 : 12
        color: Theme.glass(root.shell.blur)
        border.width: root.shell.filled ? 0 : 1
        border.color: Theme.dark ? Qt.rgba(1, 1, 1, 0.13) : Qt.rgba(0, 0, 0, 0.1)
    }
    Rectangle {
        visible: !root.compact
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; margins: root.shell.filled ? 0 : 1 }
        width: root.sideWidth - 1
        topLeftRadius: root.shell.filled ? 0 : 11
        bottomLeftRadius: topLeftRadius
        color: Theme.side()
        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.line }
    }
    MouseArea { // any empty spot moves the window
        anchors.fill: parent
        property point from
        onPressed: mouse => { from = Qt.point(mouse.x, mouse.y); }
        onPositionChanged: mouse => {
            if (pressed && Math.hypot(mouse.x - from.x, mouse.y - from.y) > 5)
                root.shell.drag();
        }
        onDoubleClicked: mouse => {
            if (mouse.y < 48)
                root.shell.fill();
        }
    }

    Side {
        id: side
        app: root
        enabled: !root.covered
        visible: !root.compact || root.listed
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; topMargin: Theme.px(46); bottomMargin: 1 }
        width: root.compact ? parent.width : root.sideWidth - 1
    }

    Item {
        id: main
        visible: !root.compact || !root.listed
        enabled: !root.covered
        anchors { fill: parent; leftMargin: root.sideWidth }
        Rectangle { // a module is painted in this color, up to its edges
            visible: root.info.module === true
            anchors { fill: parent; topMargin: root.shell.filled ? 0 : 1; rightMargin: anchors.topMargin; bottomMargin: anchors.topMargin; leftMargin: root.compact ? anchors.topMargin : 0 }
            topRightRadius: root.shell.filled ? 0 : 11
            bottomRightRadius: topRightRadius
            topLeftRadius: root.compact ? topRightRadius : 0
            bottomLeftRadius: topLeftRadius
            color: Theme.ground
        }
        Loader {
            id: holder
            anchors.fill: parent
            sourceComponent: root.info.module === true ? modulePage : ({ quick: quickPage, wifi: wifiPage, bluetooth: bluetoothPage, displays: displaysPage, power: powerPage, keyboard: keyboardPage, mouse: mousePage, tablet: tabletPage })[root.info.id] ?? groupPage
            transform: Translate { id: slide }
            ParallelAnimation {
                id: turn
                NumberAnimation { target: holder; property: "opacity"; from: 0.2; to: 1; duration: Theme.calm; easing.type: Easing.OutCubic }
                NumberAnimation { target: slide; property: "y"; from: 8; to: 0; duration: Theme.calm; easing.type: Easing.OutCubic }
            }
        }
        Component { id: quickPage; QuickPage { app: root } }
        Component { id: wifiPage; WifiPage { app: root } }
        Component { id: bluetoothPage; BluetoothPage { app: root } }
        Component { id: keyboardPage; KeyboardPage { app: root } }
        Component { id: mousePage; MousePage { app: root } }
        Component { id: tabletPage; TabletPage { app: root } }
        Component { id: displaysPage; DisplaysPage { app: root } }
        Component { id: powerPage; PowerPage { app: root } }
        Component { id: groupPage; GroupPage { app: root } }
        Component { id: modulePage; ModulePage { app: root } }
    }
    WindowButtons { x: 18; y: 2.5 + Theme.px(15); shell: root.shell }

    Toast { id: note; z: 30; lift: 24 }
    ChangesSheet { app: root }
    AskSheet { id: question; app: root }
    PasswordSheet { id: password; app: root }
    ShareSheet { id: share; app: root }
    PairSheet { id: pair; app: root }
    ConfirmSheet { id: confirm; app: root }
    Picker { id: picker; property Item from; onClosed: from?.forceActiveFocus() }

    Repeater { // the edges resize the window
        model: root.shell.filled ? [] : [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge | Qt.LeftEdge, Qt.TopEdge | Qt.RightEdge, Qt.BottomEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge]
        MouseArea {
            required property int modelData
            readonly property bool atLeft: modelData & Qt.LeftEdge
            readonly property bool atRight: modelData & Qt.RightEdge
            readonly property bool atTop: modelData & Qt.TopEdge
            readonly property bool atBottom: modelData & Qt.BottomEdge
            readonly property bool corner: (atLeft || atRight) && (atTop || atBottom)
            readonly property int thick: corner ? 10 : 5
            x: atRight ? root.width - thick : atLeft ? 0 : 10
            y: atBottom ? root.height - thick : atTop ? 0 : 10
            width: atLeft || atRight ? thick : root.width - 20
            height: atTop || atBottom ? thick : root.height - 20
            cursorShape: !corner ? (atLeft || atRight ? Qt.SizeHorCursor : Qt.SizeVerCursor) : atLeft === atTop ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            onPressed: root.shell.stretch(modelData)
        }
    }
}
