// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Mouse and touchpad. Only what the chosen one can do.
Body {
    id: page
    readonly property var pointers: app.pointers
    readonly property var factors: [0.1, 0.25, 0.5, 0.75, 1, 1.5, 2, 3, 4, 5]
    Component.onCompleted: pointers.refresh()
    function nearest(factor) { return factors.reduce((best, f, i) => Math.abs(f - factor) < Math.abs(factors[best] - factor) ? i : best, 0); }

    component Settings: Card {
        id: card
        required property var all // the devices of this kind
        property string chosen
        property bool pad: false
        readonly property var one: all.find(d => d.sysName === chosen) ?? all[0] ?? ({})
        function set(what, value) { page.pointers.set(one.sysName, what, value); }
        visible: all.length > 0
        Line { visible: card.all.length > 1; name: qsTr("Device"); Choice { app: page.app; label: qsTr("Device"); items: card.all.map(d => ({ name: d.name, value: d.sysName })); value: card.one.sysName; onChosen: value => card.chosen = value } }
        Line { visible: card.pad && card.one.supportsDisableEvents === true; name: qsTr("Use the touchpad"); Toggle { on: card.one.enabled === true; label: qsTr("Use the touchpad"); onToggled: on => card.set("enabled", on) } }
        Line { visible: card.one.supportsPointerAcceleration === true; name: qsTr("Speed"); Slider { label: qsTr("Speed"); from: qsTr("Slow"); to: qsTr("Fast"); value: ((card.one.pointerAcceleration ?? 0) + 1) / 2; onMoved: v => card.set("pointerAcceleration", Math.round((v * 2 - 1) * 100) / 100) } }
        Line {
            visible: card.one.supportsPointerAccelerationProfileFlat === true && card.one.supportsPointerAccelerationProfileAdaptive === true
            name: qsTr("Acceleration")
            about: qsTr("A quick move goes further than a slow one")
            Toggle { on: card.one.pointerAccelerationProfileAdaptive === true; label: qsTr("Acceleration"); onToggled: on => card.set(on ? "pointerAccelerationProfileAdaptive" : "pointerAccelerationProfileFlat", true) }
        }
        Line { visible: card.one.supportsLeftHanded === true; name: qsTr("Left-handed"); about: qsTr("The left and the right button change places"); Toggle { on: card.one.leftHanded === true; label: qsTr("Left-handed"); onToggled: on => card.set("leftHanded", on) } }
        Line { visible: card.one.scrollFactor !== undefined; name: qsTr("Scrolling speed"); Slider { label: qsTr("Scrolling speed"); from: qsTr("Slow"); to: qsTr("Fast"); steps: page.factors.length - 1; value: page.nearest(card.one.scrollFactor ?? 1) / (page.factors.length - 1); onMoved: v => card.set("scrollFactor", page.factors[Math.round(v * (page.factors.length - 1))]) } }
        Line { visible: card.one.supportsNaturalScroll === true; name: qsTr("Scroll the other way round"); about: qsTr("The page follows your fingers, as on a phone"); Toggle { on: card.one.naturalScroll === true; label: qsTr("Scroll the other way round"); onToggled: on => card.set("naturalScroll", on) } }
        Line { visible: card.pad && (card.one.tapFingerCount ?? 0) > 0; name: qsTr("Tap to click"); about: (card.one.tapFingerCount ?? 0) > 1 ? qsTr("Two fingers are a right click") : ""; Toggle { on: card.one.tapToClick === true; label: qsTr("Tap to click"); onToggled: on => card.set("tapToClick", on) } }
        Line { visible: card.pad && card.one.supportsClickMethodClickfinger === true; name: qsTr("Press with two fingers for a right click"); about: card.one.supportsClickMethodAreas === true ? qsTr("Off, it is the lower right corner") : ""; Toggle { on: card.one.clickMethodClickfinger === true; enabled: card.one.supportsClickMethodAreas === true || !on; label: qsTr("Press with two fingers for a right click"); onToggled: on => card.set(on ? "clickMethodClickfinger" : "clickMethodAreas", true) } }
        Line { visible: card.pad && card.one.supportsDisableWhileTyping === true; name: qsTr("Off while typing"); Toggle { on: card.one.disableWhileTyping === true; label: qsTr("Off while typing"); onToggled: on => card.set("disableWhileTyping", on) } }
    }

    Card {
        visible: page.pointers.known && !page.pointers.available
        Words { width: parent.width; text: qsTr("Only Plasma on Wayland tells what a mouse can do. On X11 the module of Plasma has it, where it is installed.") }
    }
    Card {
        visible: page.pointers.available && mouse.all.length === 0 && pad.all.length === 0
        Words { width: parent.width; text: qsTr("No mouse and no touchpad is connected.") }
    }
    Heading { visible: mouse.visible; topPadding: 0; text: qsTr("Mouse") }
    Settings { id: mouse; all: page.pointers.mice }
    Heading { visible: pad.visible; topPadding: mouse.visible ? 8 : 0; text: qsTr("Touchpad") }
    Settings { id: pad; pad: true; all: page.pointers.touchpads }
    Flow {
        width: parent.width
        spacing: 8
        Link { app: page.app; page: "kcm_mouse"; text: qsTr("All about the mouse") }
        Link { app: page.app; page: "kcm_touchpad"; needed: pad.all.length > 0; text: qsTr("All about the touchpad") }
        Link { app: page.app; page: "kcm_cursortheme"; text: qsTr("Pointer and its size") }
    }
}
