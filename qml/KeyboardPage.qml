// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Layouts, repeating, Num Lock and input methods.
Body {
    id: page
    readonly property var keys: app.keyboard
    readonly property var delays: [200, 1000] // ms, from and to
    readonly property var rates: [5, 60] // in a second
    function part(value, range) { return Math.max(0, Math.min(1, (value - range[0]) / (range[1] - range[0]))); }
    function whole(part, range) { return Math.round(range[0] + part * (range[1] - range[0])); }

    Heading { topPadding: 0; text: qsTr("Layouts") }
    Card {
        spacing: 4
        Words { visible: page.keys.layouts.length === 0; width: parent.width; text: page.keys.systems ? qsTr("The one of the system is in use: %1. Add yours to choose it here.").arg(page.keys.systems) : qsTr("The one of the system is in use. Add yours to choose it here.") }
        Rows {
            id: layoutRows
            all: page.keys.layouts
            key: "id"
            Item {
                id: layout
                required property string which
                readonly property var modelData: layoutRows.now[which] ?? ({})
                required property int index
                width: parent.width
                height: Theme.px(38)
                Text { x: 4; width: parent.width - buttons.width - 20; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight; text: layout.modelData.name + (layout.index === 0 && page.keys.layouts.length > 1 ? " · " + qsTr("first") : ""); textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13) }
                Row {
                    id: buttons
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    spacing: 2
                    GlyphButton { enabled: layout.index > 0; glyph: "arrow-upward"; label: qsTr("Up") + ": " + layout.modelData.name; onClicked: page.keys.move(layout.modelData.id, -1) }
                    GlyphButton { enabled: layout.index < page.keys.layouts.length - 1; glyph: "arrow-downward"; label: qsTr("Down") + ": " + layout.modelData.name; onClicked: page.keys.move(layout.modelData.id, 1) }
                    GlyphButton { glyph: "delete"; label: qsTr("Remove") + ": " + layout.modelData.name; onClicked: page.keys.remove(layout.modelData.id) }
                }
            }
        }
        PillButton {
            glyph: "add"
            text: qsTr("Add a layout…")
            enabled: !page.keys.full
            onClicked: {
                const all = page.keys.all().map(l => ({ name: l.name, symbol: l.id, value: l.id }));
                page.app.choose(this, all, -1, i => page.keys.add(all[i].value), true);
            }
        }
        Words { visible: page.keys.full; width: parent.width; text: qsTr("There can be four at a time.") }
        Line {
            visible: page.keys.layouts.length > 1
            name: qsTr("Change the layout with")
            about: qsTr("Meta+Alt+K always works, if you didn't change that shortcut")
            Choice { app: page.app; label: qsTr("Change the layout with"); items: page.keys.switches; value: page.keys.switchKey; text: items[current]?.name ?? value; onChosen: value => page.keys.setSwitchKey(value) }
        }
        TextBox { visible: page.keys.layouts.length > 0; width: parent.width; hint: qsTr("Try it here") }
    }
    Heading { text: qsTr("Keys") }
    Card {
        Line { name: qsTr("Repeat a key that is held"); Toggle { on: page.keys.repeats; label: qsTr("Repeat a key that is held"); onToggled: on => page.keys.setRepeats(on) } }
        Line { visible: page.keys.repeats; name: qsTr("Wait before it repeats"); about: qsTr("%1 ms").arg(page.keys.delay); Slider { label: qsTr("Wait before it repeats"); from: qsTr("Short"); to: qsTr("Long"); steps: 16; value: page.part(page.keys.delay, page.delays); onMoved: v => page.keys.setDelay(page.whole(v, page.delays)) } }
        Line { visible: page.keys.repeats; name: qsTr("How fast it repeats"); about: qsTr("%1 in a second").arg(page.keys.rate); Slider { label: qsTr("How fast it repeats"); from: qsTr("Slow"); to: qsTr("Fast"); steps: 11; value: page.part(page.keys.rate, page.rates); onMoved: v => page.keys.setRate(page.whole(v, page.rates)) } }
        Line { name: qsTr("Num Lock at the start"); Choice { app: page.app; label: qsTr("Num Lock at the start"); items: [{ name: qsTr("On"), value: 0 }, { name: qsTr("Off"), value: 1 }, { name: qsTr("As it was"), value: 2 }]; value: page.keys.numLock; onChosen: value => page.keys.setNumLock(value) } }
    }
    Heading { text: qsTr("Chinese, Japanese, Korean and more") }
    Card {
        Words {
            visible: page.keys.method === ""
            width: parent.width
            text: qsTr("Languages with more signs than keys need an input method. Install Fcitx 5 (fcitx5 and fcitx5-configtool) with what your language needs, such as fcitx5-chinese-addons, fcitx5-mozc for Japanese or fcitx5-hangul. Then it can be turned on here.")
        }
        Line {
            visible: page.keys.method !== ""
            name: page.keys.method
            about: page.keys.canUseMethod ? qsTr("Plasma starts it, and every window can use it") : qsTr("It is installed. On X11, or in this version, it is started by the session and not from here.")
            PillButton { visible: page.keys.canConfigureMethod; text: qsTr("Languages…"); onClicked: page.keys.configureMethod() }
            Toggle { visible: page.keys.canUseMethod; anchors.verticalCenter: parent.verticalCenter; on: page.keys.usesMethod; label: page.keys.method; onToggled: on => page.keys.setUsesMethod(on) }
        }
    }
    Flow {
        width: parent.width
        spacing: 8
        Link { app: page.app; page: "kcm_keyboard"; text: qsTr("All about the keyboard") }
        Link { app: page.app; page: "kcm_keys"; text: qsTr("Shortcuts") }
    }
}
