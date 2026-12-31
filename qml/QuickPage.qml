// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// What is changed most, on one page.
Item {
    id: page
    required property var app
    readonly property var quick: app.quick
    readonly property bool idle: quick.working === ""
    property bool all: false // every wallpaper there is
    Component.onCompleted: quick.refresh()

    readonly property var everyday: {
        app.shell.groups; // again when a module says it is of use
        return ["kcm_kscreen", "kcm_pulseaudio", "kcm_networkmanagement", "kcm_bluetooth", "kcm_powerdevilprofilesconfig", "kcm_keyboard", "kcm_notifications", "kcm_users", "kcm_updates"].map(id => app.shell.about(id)).filter(p => p.useful);
    }

    component Title: Text { color: Theme.dim; topPadding: 8; font.pixelSize: Theme.px(12); font.weight: Font.DemiBold; Accessible.role: Accessible.Heading; Accessible.name: text }
    component Group: Rectangle {
        default property alias content: inside.data
        width: parent.width
        height: inside.height + 32
        radius: 18
        color: Theme.card
        border.color: Theme.edge
        Column { id: inside; x: 16; y: 16; width: parent.width - 32; spacing: 14 }
    }
    component Words: Text { wrapMode: Text.Wrap; lineHeight: 1.12; color: Theme.dim; font.pixelSize: Theme.px(12) }

    component Mode: Rectangle { // light or dark, as a small window
        id: mode
        required property bool night
        readonly property bool set: Theme.dark === night
        readonly property color ground: night ? "#202023" : "#f4f4f6"
        readonly property color ink: night ? "#ffffff" : "#000000"
        readonly property string name: night ? qsTr("Dark") : qsTr("Light")
        function act() {
            if (page.idle && !set)
                page.quick.setDark(night);
        }
        height: Theme.px(112)
        radius: 14
        color: over.containsMouse ? Theme.hover : "transparent"
        border.width: activeFocus || set ? 2 : 1
        border.color: activeFocus ? Theme.text : set ? Theme.accent : Theme.line
        activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton
        Accessible.name: name
        Accessible.checked: set
        Accessible.onPressAction: act()
        Keys.onSpacePressed: act()
        Keys.onReturnPressed: act()
        Keys.onLeftPressed: nextItemInFocusChain(false).forceActiveFocus()
        Keys.onRightPressed: nextItemInFocusChain(true).forceActiveFocus()
        Rectangle {
            id: window
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 9 }
            height: parent.height - Theme.px(30) - 9
            radius: 8
            color: mode.ground
            border.color: Qt.alpha(mode.ink, 0.12)
            clip: true
            Rectangle { x: 1; y: 1; width: parent.width * 0.3; height: parent.height - 2; topLeftRadius: 7; bottomLeftRadius: 7; color: Qt.alpha(mode.ink, 0.06) }
            Column {
                x: 9
                y: 10
                spacing: 6
                Rectangle { width: window.width * 0.2; height: 6; radius: 3; color: Theme.accent }
                Repeater { model: 3; Rectangle { required property int index; width: window.width * (0.18 - index * 0.03); height: 5; radius: 2.5; color: Qt.alpha(mode.ink, 0.22) } }
            }
            Column {
                x: window.width * 0.3 + 12
                y: 10
                spacing: 6
                Rectangle { width: window.width * 0.32; height: 7; radius: 3.5; color: Qt.alpha(mode.ink, 0.6) }
                Repeater { model: 2; Rectangle { required property int index; width: window.width * (0.55 - index * 0.13); height: 5; radius: 2.5; color: Qt.alpha(mode.ink, 0.2) } }
            }
        }
        Row {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 6 }
            spacing: 6
            height: Theme.px(20)
            Glyph { anchors.verticalCenter: parent.verticalCenter; name: mode.night ? "bedtime" : "light-mode"; size: Theme.px(15); color: mode.set ? Theme.accent : Theme.dim }
            Text { anchors.verticalCenter: parent.verticalCenter; text: mode.name; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: mode.set ? Font.DemiBold : Font.Normal }
        }
        MouseArea { id: over; anchors.fill: parent; hoverEnabled: true; onClicked: mode.act() }
    }

    component Dot: Item { // an accent
        id: dot
        property string value
        property string name
        property color tint: "transparent"
        property string glyph
        property bool set: page.quick.accent.toLowerCase() === value.toLowerCase()
        signal clicked
        width: Theme.px(30)
        height: width
        activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton
        Accessible.name: name
        Accessible.checked: set
        Accessible.onPressAction: clicked()
        Keys.onSpacePressed: clicked()
        Keys.onReturnPressed: clicked()
        Keys.onLeftPressed: nextItemInFocusChain(false).forceActiveFocus()
        Keys.onRightPressed: nextItemInFocusChain(true).forceActiveFocus()
        Rectangle { anchors.fill: parent; radius: width / 2; color: "transparent"; border.width: 2; border.color: dot.activeFocus ? Theme.text : dot.set ? (dot.glyph ? Theme.accent : dot.tint) : "transparent" }
        Rectangle {
            anchors { fill: parent; margins: 4 }
            radius: width / 2
            color: dot.glyph ? Theme.action : dot.tint
            border.width: 1
            border.color: Theme.edge
            scale: over.pressed ? 0.9 : 1
            Glyph { visible: dot.glyph !== ""; anchors.centerIn: parent; name: dot.glyph; size: Theme.px(14); color: dot.set ? Theme.accent : Theme.dim }
        }
        MouseArea { id: over; anchors.fill: parent; hoverEnabled: true; onClicked: { tip.hide(); dot.clicked(); } }
        Tip { id: tip; shown: over.containsMouse; text: dot.name }
    }

    component Paper: Rectangle { // a wallpaper
        id: paper
        property string path
        property string name
        property url picture
        readonly property bool set: path !== "" && path === page.quick.wallpaper
        function act() {
            if (page.idle)
                page.quick.setWallpaper(path);
        }
        radius: 12
        color: Theme.action
        activeFocusOnTab: true
        onActiveFocusChanged: if (activeFocus) page.reveal(paper)
        Accessible.role: Accessible.RadioButton
        Accessible.name: name
        Accessible.checked: set
        Accessible.onPressAction: act()
        Keys.onSpacePressed: act()
        Keys.onReturnPressed: act()
        Keys.onLeftPressed: nextItemInFocusChain(false).forceActiveFocus()
        Keys.onRightPressed: nextItemInFocusChain(true).forceActiveFocus()
        Picture { anchors { fill: parent; margins: 4 } radius: 9; picture: paper.picture }
        Rectangle { anchors.fill: parent; radius: parent.radius; color: over.containsMouse ? Theme.hover : "transparent"; border.width: paper.activeFocus || paper.set ? 2 : 0; border.color: paper.activeFocus ? Theme.text : Theme.accent }
        MouseArea { id: over; anchors.fill: parent; hoverEnabled: true; onClicked: { tip.hide(); paper.act(); } }
        Tip { id: tip; shown: over.containsMouse; text: paper.name; above: true }
    }

    component Way: Item { // to the settings of another program
        id: way
        property string name
        property string about
        property string icon
        property bool runs: true
        readonly property string action: runs ? qsTr("Open") : qsTr("Start")
        signal clicked
        width: parent.width
        height: Math.max(Theme.px(38), said.height)
        Icon { id: mark; anchors.verticalCenter: parent.verticalCenter; size: Theme.px(30); name: way.icon }
        Rectangle { // the bar has no icon: a screen with it
            visible: way.icon === ""
            anchors { fill: mark; margins: 1; topMargin: 4; bottomMargin: 4 }
            radius: 5
            color: Theme.dark ? "#4a4a50" : "#d6d6dc"
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: parent.width * 0.5; height: parent.height * 0.32; bottomLeftRadius: 4; bottomRightRadius: 4; color: "#000000" }
        }
        Column {
            id: said
            anchors { left: mark.right; leftMargin: 12; right: go.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
            Text { width: parent.width; elide: Text.ElideRight; text: way.name; color: Theme.text; font.pixelSize: Theme.px(13) }
            Words { width: parent.width; text: way.about }
        }
        PillButton { id: go; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: way.action; Accessible.name: way.name + ": " + way.action; onClicked: way.clicked() }
    }

    function reveal(item) {
        const at = item.mapToItem(column, 0, 0).y;
        body.contentY = Math.max(0, Math.min(body.contentHeight - body.height, Math.max(at + item.height + 16 - body.height, Math.min(at - 16, body.contentY))));
    }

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
            spacing: 10

            Title { topPadding: 0; text: qsTr("Colors") }
            Group {
                Grid {
                    id: modes
                    width: parent.width
                    columns: 2
                    spacing: 12
                    Mode { night: false; width: (modes.width - 12) / 2 }
                    Mode { night: true; width: (modes.width - 12) / 2 }
                }
                Words { visible: page.quick.automatic; width: parent.width; text: qsTr("Plasma now changes it by itself, by day and night. Choosing one here turns that off.") }
                Flow {
                    width: parent.width
                    spacing: 6
                    enabled: page.idle
                    Text { height: Theme.px(30); verticalAlignment: Text.AlignVCenter; rightPadding: 8; text: qsTr("Accent"); color: Theme.text; font.pixelSize: Theme.px(13) }
                    Repeater {
                        model: page.quick.accents
                        Dot { required property var modelData; value: modelData.id; name: modelData.name; tint: Theme.dark ? modelData.dark : modelData.light; onClicked: page.quick.setAccent(value) }
                    }
                    Dot { value: "wallpaper"; name: qsTr("From the wallpaper"); glyph: "wallpaper"; onClicked: page.quick.setAccent(value) }
                    Dot { visible: !page.quick.look; value: ""; name: qsTr("The one of the color scheme"); glyph: "palette"; onClicked: page.quick.setAccent("") }
                    Dot { readonly property bool own: page.quick.accent.startsWith("#") && !page.quick.accents.some(a => a.id === page.quick.accent); set: own; name: qsTr("Another color…"); glyph: own ? "" : "colorize"; tint: own ? page.quick.accent : "transparent"; onClicked: page.quick.pickAccent() }
                }
                Item {
                    visible: page.quick.hasLook
                    width: parent.width
                    height: Math.max(Theme.px(26), waldrich.height)
                    Column {
                        id: waldrich
                        anchors { left: parent.left; right: toggle.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
                        Text { text: qsTr("The look of Waldrich"); color: Theme.text; font.pixelSize: Theme.px(13) }
                        Words { width: parent.width; text: page.quick.look ? qsTr("Windows, bar, dock and apps share these colors. Off, everything goes back to how it was before.") : qsTr("Off: the colors of Plasma are changed. On, windows, bar, dock and apps share one look.") }
                    }
                    Toggle { id: toggle; anchors { right: parent.right; verticalCenter: parent.verticalCenter } enabled: page.idle; on: page.quick.working === "look" ? !page.quick.look : page.quick.look; label: qsTr("The look of Waldrich"); onToggled: on => page.quick.setLook(on) }
                }
            }

            Title { visible: papers.visible; text: qsTr("Wallpaper") }
            Group {
                id: papers
                visible: page.quick.hasDesktop
                Grid {
                    id: grid
                    readonly property int few: columns * 2
                    readonly property string now: page.quick.wallpaper
                    property var list: []
                    // The one in use comes first, but nothing moves away from below the mouse when another one is chosen
                    function arrange() {
                        const all = page.quick.wallpapers;
                        if (list.length >= all.length && list.slice(0, page.all ? list.length : few).some(w => w.path === now))
                            return;
                        const first = all.find(w => w.path === now) ?? (now ? { path: now, name: now.split("/").pop(), picture: page.quick.wallpaperPicture } : null);
                        const rest = all.filter(w => w.path !== now);
                        list = first ? [first, ...rest] : rest;
                    }
                    onNowChanged: arrange()
                    Component.onCompleted: arrange()
                    Connections { target: page.quick; function onWallpapersChanged() { grid.arrange(); } }
                    width: parent.width
                    columns: Math.max(2, Math.floor((width + 8) / (Theme.px(150) + 8)))
                    spacing: 8
                    Repeater {
                        model: page.all ? grid.list : grid.list.slice(0, grid.few)
                        Paper { required property var modelData; path: modelData.path; name: modelData.name; picture: modelData.picture; width: (grid.width - (grid.columns - 1) * 8) / grid.columns; height: width * 0.6 }
                    }
                }
                Flow {
                    width: parent.width
                    spacing: 8
                    PillButton { glyph: "folder-open"; text: qsTr("Choose a picture…"); onClicked: page.quick.pickWallpaper() }
                    PillButton { visible: grid.list.length > grid.few; glyph: "grid-view"; text: page.all ? qsTr("Fewer") : qsTr("All %1").arg(grid.list.length); onClicked: page.all = !page.all }
                    PillButton { visible: page.app.shell.about("kcm_wallpaper").id !== undefined; glyph: "monitor"; text: qsTr("Each screen, slideshow…"); onClicked: page.app.open("kcm_wallpaper") }
                }
            }

            Title { visible: ways.visible; text: qsTr("Bar and dock") }
            Group {
                id: ways
                visible: page.quick.hasBar || page.quick.hasDock
                Way { visible: page.quick.hasBar; name: qsTr("Bar"); about: runs ? qsTr("What the island at the top shows, and how") : qsTr("It isn't running."); runs: page.quick.barRuns; onClicked: page.quick.openBar() }
                Way { visible: page.quick.hasDock; name: qsTr("Dock"); about: runs ? qsTr("Its layouts, and how it behaves") : qsTr("It isn't running."); runs: page.quick.dockRuns; icon: "waldrichdock"; onClicked: page.quick.openDock() }
            }

            Title { visible: page.everyday.length > 0; text: qsTr("More for every day") }
            PageGrid { width: parent.width; brief: true; app: page.app; pages: page.everyday }
        }
    }
    Thumb { list: body }
}
