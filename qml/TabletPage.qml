// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A graphics tablet: where the pen draws, how hard it has to press, and what the buttons do.
Body {
    id: page
    readonly property var pointers: app.pointers
    readonly property var all: pointers.tablets
    property string chosen
    readonly property var one: all.find(t => t.name === chosen) ?? all[0] ?? null
    readonly property var pen: one?.pen ?? ({})
    readonly property var pad: one?.pad ?? ({})
    readonly property rect area: pen.inputArea ?? Qt.rect(0, 0, 1, 1)
    readonly property real shape: pen.size && pen.size.height > 0 ? pen.size.width / pen.size.height : 1.6
    Component.onCompleted: pointers.refresh()
    readonly property var curves: [{ name: qsTr("Soft: a light touch is enough"), value: "0,0.4;0.6,1;" }, { name: qsTr("Normal"), value: "0,0;1,1;" }, { name: qsTr("Firm: for a heavy hand"), value: "0.4,0;1,0.6;" }]
    readonly property var actions: [{ name: qsTr("What the app does with it"), value: "" }, { name: qsTr("Nothing"), value: "Disabled" }, { name: qsTr("Undo"), symbol: "Ctrl+Z", value: "Ctrl+Z" }, { name: qsTr("Redo"), symbol: "Ctrl+Shift+Z", value: "Ctrl+Shift+Z" },
        { name: qsTr("Copy"), symbol: "Ctrl+C", value: "Ctrl+C" }, { name: qsTr("Paste"), symbol: "Ctrl+V", value: "Ctrl+V" }, { name: qsTr("Save"), symbol: "Ctrl+S", value: "Ctrl+S" }, { name: qsTr("Bigger"), symbol: "Ctrl++", value: "Ctrl++" }, { name: qsTr("Smaller"), symbol: "Ctrl+-", value: "Ctrl+-" },
        { name: qsTr("Bigger brush"), symbol: "]", value: "]" }, { name: qsTr("Smaller brush"), symbol: "[", value: "[" }, { name: qsTr("Brush"), symbol: "B", value: "B" }, { name: qsTr("Eraser"), symbol: "E", value: "E" }]
    property int told: 0
    Connections { target: page.pointers; function onChanged() { page.told++; } }

    component Button: Line {
        id: button
        required property bool pen
        required property string tablet
        required property int number
        readonly property string now: { page.told; return page.pointers.button(pen, tablet, number); }
        Choice { app: page.app; label: button.name; items: page.actions; value: button.now; text: items[current]?.name ?? button.now; onChosen: value => page.pointers.setButton(button.pen, button.tablet, button.number, value) }
    }

    Card {
        visible: page.pointers.known && page.one === null
        Words { width: parent.width; text: qsTr("No graphics tablet is connected.") }
    }
    Card {
        visible: page.one !== null
        Line { visible: page.all.length > 1; name: qsTr("Tablet"); Choice { app: page.app; label: qsTr("Tablet"); items: page.all.map(t => ({ name: t.name, value: t.name })); value: page.one?.name; onChosen: value => page.chosen = value } }
        Words { visible: page.all.length === 1; width: parent.width; text: page.one?.name ?? ""; color: Theme.text; font.pixelSize: Theme.px(13) }
        Line {
            name: qsTr("It draws on")
            Choice {
                app: page.app
                label: qsTr("It draws on")
                items: [{ name: qsTr("The screen with the window in use"), value: "" }, ...page.pointers.screens.map(s => ({ name: s, value: s })), { name: qsTr("All screens together"), value: "*" }]
                value: page.pen.mapToWorkspace ? "*" : page.pen.outputName ?? ""
                text: items[current]?.name ?? value
                onChosen: value => page.pointers.setScreen(page.pen.sysName, value)
            }
        }
        Line { visible: page.pen.supportsLeftHanded === true; name: qsTr("Left-handed"); about: qsTr("The tablet lies the other way round, with its buttons at the right"); Toggle { on: page.pen.leftHanded === true; label: qsTr("Left-handed"); onToggled: on => page.pointers.set(page.pen.sysName, "leftHanded", on) } }
    }
    Heading { visible: field.visible; text: qsTr("The part of the tablet that is used") }
    Card {
        id: field
        visible: page.one !== null && page.pen.supportsInputArea === true
        Item {
            width: parent.width
            height: Theme.px(190)
            Rectangle {
                id: board
                anchors.centerIn: parent
                height: Math.min(parent.height, parent.width / page.shape)
                width: height * page.shape
                radius: 12
                color: Theme.dark ? "#38383c" : "#e2e2e8"
                border.color: Theme.line
                Rectangle {
                    id: used
                    function tell() { page.pointers.setArea(page.pen.sysName, x / board.width, y / board.height, width / board.width, height / board.height); }
                    function step(dx, dy, dw, dh) { const a = page.area; page.pointers.setArea(page.pen.sysName, a.x + dx, a.y + dy, a.width + dw, a.height + dh); }
                    x: page.area.x * board.width
                    y: page.area.y * board.height
                    width: page.area.width * board.width
                    height: page.area.height * board.height
                    radius: 10
                    color: Qt.alpha(Theme.accent, 0.28)
                    border.width: 2
                    border.color: activeFocus ? Theme.text : Theme.accent
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: qsTr("The part of the tablet that is used")
                    Accessible.description: qsTr("The arrow keys move it, with Shift they change its size")
                    Keys.onPressed: event => {
                        const way = ({ [Qt.Key_Left]: [-0.05, 0], [Qt.Key_Right]: [0.05, 0], [Qt.Key_Up]: [0, -0.05], [Qt.Key_Down]: [0, 0.05] })[event.key];
                        if (!way)
                            return;
                        event.modifiers & Qt.ShiftModifier ? step(0, 0, way[0], way[1]) : step(way[0], way[1], 0, 0);
                        event.accepted = true;
                    }
                    MouseArea {
                        anchors.fill: parent
                        preventStealing: true
                        cursorShape: Qt.SizeAllCursor
                        drag { target: used; minimumX: 0; minimumY: 0; maximumX: board.width - used.width; maximumY: board.height - used.height }
                        onPressed: used.forceActiveFocus()
                        onReleased: if (drag.active) used.tell()
                    }
                    Rectangle { // the corner that changes the size
                        anchors { right: parent.right; bottom: parent.bottom; margins: -5 }
                        width: 16
                        height: 16
                        radius: 8
                        color: Theme.accent
                        MouseArea {
                            anchors { fill: parent; margins: -6 }
                            preventStealing: true
                            cursorShape: Qt.SizeFDiagCursor
                            onPositionChanged: mouse => {
                                const at = mapToItem(board, mouse.x, mouse.y);
                                used.width = Math.max(board.width * 0.1, Math.min(board.width, at.x) - used.x);
                                used.height = Math.max(board.height * 0.1, Math.min(board.height, at.y) - used.y);
                            }
                            onReleased: used.tell()
                        }
                    }
                }
            }
        }
        Flow {
            width: parent.width
            spacing: 8
            PillButton { text: qsTr("All of it"); onClicked: page.pointers.setArea(page.pen.sysName, 0, 0, 1, 1) }
            PillButton { // so that a circle stays one
                text: qsTr("In the shape of the screen")
                onClicked: {
                    const screen = Screen.width / Screen.height, w = Math.min(1, screen / page.shape), h = Math.min(1, page.shape / screen);
                    page.pointers.setArea(page.pen.sysName, (1 - w) / 2, (1 - h) / 2, w, h);
                }
            }
        }
    }
    Heading { visible: page.one !== null; text: qsTr("Pen") }
    Card {
        visible: page.one !== null
        Line {
            visible: page.pen.pressureCurve !== undefined
            name: qsTr("Pressure")
            Choice { app: page.app; label: qsTr("Pressure"); items: page.curves; value: page.pen.pressureCurve || page.pen.defaultPressureCurve || "0,0;1,1;"; text: items[current]?.name ?? qsTr("Your own curve"); onChosen: value => page.pointers.set(page.pen.sysName, "pressureCurve", value) }
        }
        // the codes of the kernel: BTN_STYLUS, BTN_STYLUS2, BTN_STYLUS3
        Button { pen: true; tablet: page.pen.name ?? ""; number: 331; name: qsTr("Lower button") }
        Button { pen: true; tablet: page.pen.name ?? ""; number: 332; name: qsTr("Upper button") }
    }
    Heading { visible: buttons.visible; text: qsTr("Buttons of the tablet") }
    Card {
        id: buttons
        visible: page.one !== null && (page.pad.tabletPadButtonCount ?? 0) > 0
        Repeater {
            model: Math.min(24, page.pad.tabletPadButtonCount ?? 0)
            Button { required property int index; pen: false; tablet: page.pad.name ?? ""; number: index; name: qsTr("Button %1").arg(index + 1) }
        }
    }
    Flow { width: parent.width; Link { app: page.app; page: "kcm_tablet"; text: qsTr("All about the tablet, calibration and a test") } }
}
