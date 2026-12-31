// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The screens: where they are, and what each one does.
Item {
    id: page
    required property var app
    readonly property var screens: app.screens
    readonly property var list: screens.list
    readonly property bool still: !screens.busy && screens.asking === 0
    property string chosen
    readonly property var one: list.find(s => s.name === chosen) ?? list.find(s => s.main) ?? list[0] ?? null
    readonly property var placed: list.filter(s => s.on && s.mirror === "")
    readonly property bool several: list.length > 1
    readonly property int lit: list.filter(s => s.on).length

    function set(what, value) { screens.set(one.name, what, value); }
    function rate(hz) { return qsTr("%1 Hz").arg(Number(hz).toLocaleString(Qt.locale(), "f", Math.abs(hz - Math.round(hz)) < 0.05 ? 0 : 2)); }
    function sizes(screen) { // each once, the biggest first
        const seen = {}, out = [];
        for (const mode of screen.modes) {
            const value = mode.width + "x" + mode.height;
            if (seen[value]) {
                if (mode.best)
                    seen[value].symbol = qsTr("Recommended");
                continue;
            }
            out.push(seen[value] = { name: mode.width + " × " + mode.height, value: value, symbol: mode.best ? qsTr("Recommended") : "", area: mode.width * mode.height });
        }
        return out.sort((a, b) => b.area - a.area);
    }
    function rates(screen) {
        const all = screen.modes.filter(m => m.width === screen.width && m.height === screen.height).map(m => m.rate).sort((a, b) => b - a);
        return all.filter((r, i) => i === 0 || all[i - 1] - r > 0.005).map(r => ({ name: rate(r), value: r }));
    }
    function scales(screen) {
        const all = [1, 1.25, 1.5, 1.75, 2, 2.25, 2.5, 3];
        if (!all.some(s => Math.abs(s - screen.scale) < 0.001))
            all.push(screen.scale);
        return all.sort((a, b) => a - b).map(s => ({ name: Math.round(s * 100) + "%", value: Math.abs(s - screen.scale) < 0.001 ? screen.scale : s }));
    }
    function missing(screen) { // what this one can't, in a sentence
        const out = [screen.canVrr ? "" : qsTr("variable refresh rate"), screen.canHdr ? "" : qsTr("HDR"), screen.canProfile ? "" : qsTr("color profiles")].filter(t => t);
        return out.length ? qsTr("Not possible with this screen, its cable or the graphics driver: %1.").arg(out.join(", ")) : "";
    }

    Head { id: head; app: page.app; width: parent.width }
    Flickable {
        id: body
        anchors { fill: parent; topMargin: head.height; leftMargin: page.app.compact ? 14 : 22; rightMargin: 8; bottomMargin: foot.visible ? foot.height : 2 }
        contentHeight: column.height + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: column
            width: body.width - 14
            spacing: 10

            Rectangle { // the screens to scale
                id: room
                visible: page.list.length > 0
                width: parent.width
                height: Math.min(Theme.px(250), Math.max(Theme.px(150), page.height * 0.42))
                radius: 18
                color: Theme.card
                border.color: Theme.edge
                clip: true
                property var frame: ({ x: 0, y: 0, w: 1, h: 1 }) // of all of them; it stays as it is while one is dragged
                readonly property real ratio: Math.min((width - 48) / frame.w, (height - 56) / frame.h, 0.2)
                function measure() {
                    const right = Math.max(1, ...page.placed.map(s => s.x + s.wide)), bottom = Math.max(1, ...page.placed.map(s => s.y + s.high));
                    frame = { x: 0, y: 0, w: right, h: bottom };
                }
                Connections { target: page; function onPlacedChanged() { room.measure(); } }
                Component.onCompleted: measure()
                Repeater {
                    model: page.placed.map(s => s.name).length // the same items while they move, or a drag would end
                    Rectangle {
                        id: screen
                        required property int index
                        readonly property var its: page.placed[index] ?? ({ name: "", title: "", x: 0, y: 0, wide: 0, high: 0 })
                        readonly property bool on: page.one?.name === its.name
                        readonly property point home: Qt.point((room.width - room.frame.w * room.ratio) / 2 + its.x * room.ratio, (room.height - Theme.px(16) - room.frame.h * room.ratio) / 2 + its.y * room.ratio)
                        x: hand.drag.active ? x : home.x
                        y: hand.drag.active ? y : home.y
                        Behavior on x { enabled: !hand.drag.active && !hand.pressed; NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
                        Behavior on y { enabled: !hand.drag.active && !hand.pressed; NumberAnimation { duration: Theme.calm; easing.type: Easing.OutCubic } }
                        z: hand.pressed ? 2 : on ? 1 : 0
                        width: its.wide * room.ratio
                        height: its.high * room.ratio
                        radius: 7
                        color: on ? Qt.tint(Theme.sheet, Qt.alpha(Theme.accent, 0.28)) : Theme.dark ? "#48484d" : "#dcdce2"
                        border.width: activeFocus || on ? 2 : 1
                        border.color: activeFocus ? Theme.text : on ? Theme.accent : Theme.faint
                        activeFocusOnTab: true
                        onActiveFocusChanged: if (activeFocus) page.chosen = its.name
                        Accessible.role: Accessible.Button
                        Accessible.name: its.title + (its.main ? ", " + qsTr("main screen") : "")
                        Accessible.description: page.placed.length > 1 ? qsTr("The arrow keys put it on another side") : ""
                        Accessible.onPressAction: page.chosen = its.name
                        Keys.onPressed: event => {
                            const way = ({ [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] })[event.key];
                            if (!way || !page.still || page.placed.length < 2)
                                return;
                            page.screens.step(its.name, way[0], way[1]);
                            event.accepted = true;
                        }
                        Text { anchors { top: parent.top; right: parent.right; margins: 5 } visible: screen.its.main === true && page.several && parent.height > Theme.px(40); text: "★"; color: Theme.accent; font.pixelSize: Theme.px(12) }
                        Text {
                            anchors.centerIn: parent
                            width: parent.width - 10
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                            text: screen.its.title
                            textFormat: Text.PlainText
                            color: Theme.text
                            font.pixelSize: Theme.px(12)
                            font.weight: screen.on ? Font.DemiBold : Font.Normal
                        }
                        MouseArea {
                            id: hand
                            anchors.fill: parent
                            preventStealing: true
                            enabled: page.still
                            cursorShape: page.placed.length > 1 ? Qt.SizeAllCursor : Qt.ArrowCursor
                            drag { target: page.placed.length > 1 ? screen : null; threshold: 4 }
                            onPressed: screen.forceActiveFocus()
                            onReleased: {
                                if (!drag.active)
                                    return;
                                const name = screen.its.name;
                                page.screens.move(name, screen.its.x + (screen.x - screen.home.x) / room.ratio, screen.its.y + (screen.y - screen.home.y) / room.ratio);
                            }
                        }
                    }
                }
                Words { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 9 } visible: page.placed.length > 1; text: qsTr("Drag them to how they stand on your desk."); font.pixelSize: Theme.px(11) }
            }
            Flow { // also those that are off or show another one
                visible: page.several
                width: parent.width
                spacing: 8
                Repeater {
                    model: page.list.length
                    PillButton {
                        required property int index
                        readonly property var its: page.list[index] ?? ({ name: "", title: "" })
                        readonly property bool on: page.one?.name === its.name
                        text: its.title + (its.on === false ? " · " + qsTr("off") : its.mirror ? " · " + qsTr("mirrors") : "")
                        glyph: "monitor"
                        color: on ? Qt.alpha(Theme.accent, Theme.dark ? 0.3 : 0.18) : Theme.action
                        Accessible.role: Accessible.RadioButton
                        Accessible.checked: on
                        onClicked: page.chosen = its.name
                    }
                }
            }

            Card {
                visible: page.one !== null
                enabled: page.still
                spacing: 12
                Line { // the last one stays on
                    visible: page.several
                    name: qsTr("Use this screen")
                    Toggle { on: page.one?.on ?? false; enabled: page.lit > 1 || !on; label: qsTr("Use this screen"); onToggled: on => page.set("on", on) }
                }
                Line {
                    visible: page.several && (page.one?.on ?? false)
                    name: qsTr("Main screen")
                    about: qsTr("With the bar, the dock and new windows")
                    Toggle { on: page.one?.main ?? false; enabled: !on && page.one?.mirror === ""; label: qsTr("Main screen"); onToggled: page.set("main", true) }
                }
                Line {
                    visible: page.several && (page.one?.on ?? false)
                    name: qsTr("Shows")
                    Choice {
                        app: page.app
                        label: qsTr("Shows")
                        items: [{ name: qsTr("Its own picture"), value: "" }, ...page.placed.filter(s => s.name !== page.one?.name).map(s => ({ name: qsTr("The same as %1").arg(s.title), value: s.name }))]
                        value: page.one?.mirror ?? ""
                        enabled: page.placed.length > 1 || value !== ""
                        onChosen: value => page.set("mirror", value)
                    }
                }
                Line {
                    visible: page.one?.on ?? false
                    name: qsTr("Resolution")
                    Choice { app: page.app; label: qsTr("Resolution"); items: page.one ? page.sizes(page.one) : []; value: page.one ? page.one.width + "x" + page.one.height : ""; enabled: items.length > 1; onChosen: value => page.set("size", value) }
                }
                Line {
                    visible: page.one?.on ?? false
                    name: qsTr("Refresh rate")
                    Choice { app: page.app; label: qsTr("Refresh rate"); items: page.one ? page.rates(page.one) : []; value: page.one?.rate; text: page.one ? page.rate(page.one.rate) : ""; enabled: items.length > 1; onChosen: value => page.set("rate", value) }
                }
                Line {
                    visible: (page.one?.on ?? false) && page.one.mirror === ""
                    name: qsTr("Scale")
                    about: qsTr("How big text and windows are on it")
                    Choice { app: page.app; label: qsTr("Scale"); items: page.one ? page.scales(page.one) : []; value: page.one?.scale; onChosen: value => page.set("scale", value) }
                }
                Line {
                    visible: page.one?.on ?? false
                    name: qsTr("Rotation")
                    Choice {
                        app: page.app
                        label: qsTr("Rotation")
                        items: [{ name: qsTr("Not turned"), value: 1 }, { name: qsTr("Turned to the left"), value: 2 }, { name: qsTr("Turned to the right"), value: 8 }, { name: qsTr("Upside down"), value: 4 }]
                        value: page.one?.rotation
                        text: items[current]?.name ?? qsTr("Mirrored")
                        onChosen: value => page.set("rotation", value)
                    }
                }
                Line {
                    visible: (page.one?.on ?? false) && page.one.canVrr
                    name: qsTr("Variable refresh rate")
                    about: qsTr("Smoother games and videos")
                    Choice { app: page.app; label: qsTr("Variable refresh rate"); items: [{ name: qsTr("Never"), value: 0 }, { name: qsTr("In full screen"), value: 2 }, { name: qsTr("Always"), value: 1 }]; value: page.one?.vrr; onChosen: value => page.set("vrr", value) }
                }
                Line {
                    visible: (page.one?.on ?? false) && page.one.canHdr
                    name: qsTr("HDR")
                    about: qsTr("More colors and brighter highlights, in what is made for it")
                    Toggle { on: page.one?.hdr ?? false; label: qsTr("HDR"); onToggled: on => page.set("hdr", on) }
                }
                Line {
                    visible: (page.one?.on ?? false) && page.one.canProfile
                    name: qsTr("Color profile")
                    about: page.one?.hdr ? qsTr("With HDR the screen's own colors are used") : page.one?.profile === 1 ? (page.one.profileFile || "").split("/").pop() : ""
                    Choice {
                        app: page.app
                        label: qsTr("Color profile")
                        enabled: !page.one?.hdr
                        items: [{ name: qsTr("None"), value: 0 }, ...(page.one?.canOwnProfile ? [{ name: qsTr("The one built in"), value: 2 }] : []), { name: qsTr("A file (ICC)…"), value: 1 }]
                        value: page.one?.profile
                        onChosen: value => value === 1 ? page.screens.pickProfile(page.one.name) : page.set("profile", value)
                    }
                }
                Words { visible: text !== ""; width: parent.width; text: page.one?.on ? page.missing(page.one) : "" }
            }

            Card { // no screens to be had
                visible: page.screens.known && page.list.length === 0
                Words { width: parent.width; text: qsTr("Plasma gives no way to change the screens here. That is so on X11 since Plasma 6.8, and on other desktops.") }
            }

            Heading { visible: night.visible; text: qsTr("Night Light") }
            Card {
                id: night
                visible: page.screens.canNight
                Line {
                    name: qsTr("Warmer colors at night")
                    about: qsTr("Easier on the eyes in the evening")
                    Toggle { on: page.screens.night; label: qsTr("Night Light"); onToggled: on => page.screens.setNight(on) }
                }
            }
            Flow {
                width: parent.width
                spacing: 8
                Link { app: page.app; page: "kcm_kscreen"; text: qsTr("All about the screens") }
                Link { app: page.app; page: "kcm_nightlight"; text: qsTr("Night Light: times and warmth") }
            }
        }
    }
    Thumb { list: body }
    Foot {
        id: foot
        app: page.app
        visible: page.list.length > 0
        changed: page.screens.changed
        still: page.still
        onApply: page.screens.apply()
        onReset: page.screens.reset()
    }
}
