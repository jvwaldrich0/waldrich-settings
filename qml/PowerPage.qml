// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// The battery, the profile and when things go to sleep. Only what this computer has.
Item {
    id: page
    required property var app
    readonly property var power: app.power
    readonly property var times: [60, 120, 180, 300, 600, 900, 1200, 1800, 2700, 3600, 7200, 10800]

    function length(seconds) {
        if (seconds === 0)
            return qsTr("Never");
        const h = Math.floor(seconds / 3600), m = Math.floor(seconds / 60) % 60, s = seconds % 60;
        return [h ? qsTr("%1 h").arg(h) : "", m ? qsTr("%1 min").arg(m) : "", s ? qsTr("%1 s").arg(s) : ""].filter(t => t).join(" ");
    }
    function lengths(now) { // the usual ones, and the one it has
        const all = times.includes(now) || now === 0 ? times : [...times, now].sort((a, b) => a - b);
        return [...all, 0].map(t => ({ name: length(t), value: t }));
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

            Heading { visible: batteries.visible; topPadding: 0; text: qsTr("Battery") }
            Card {
                id: batteries
                visible: page.power.batteries.length > 0
                Repeater {
                    model: page.power.batteries
                    Item {
                        id: battery
                        required property var modelData
                        readonly property bool low: modelData.percent <= 10
                        width: parent.width
                        height: Math.max(Theme.px(36), said.height)
                        Accessible.role: Accessible.StaticText
                        Accessible.name: modelData.name + ", " + modelData.percent + "%. " + details.text
                        Rectangle {
                            id: mark
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.px(36)
                            height: width
                            radius: 12
                            color: Qt.alpha(battery.low ? Theme.danger : Theme.accent, 0.18)
                            Glyph { anchors.centerIn: parent; name: battery.modelData.glyph; size: Theme.px(19); color: battery.low ? Theme.danger : Theme.accent }
                        }
                        Column {
                            id: said
                            anchors { left: mark.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                            spacing: 5
                            Item {
                                width: parent.width
                                height: name.height
                                Text { id: name; width: parent.width - percent.width - 10; elide: Text.ElideRight; text: battery.modelData.name; textFormat: Text.PlainText; color: Theme.text; font.pixelSize: Theme.px(13) }
                                Text { id: percent; anchors.right: parent.right; text: battery.modelData.percent + "%"; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: Font.DemiBold }
                            }
                            Rectangle {
                                width: parent.width
                                height: 5
                                radius: 2.5
                                color: Theme.track
                                Rectangle { width: Math.max(5, parent.width * battery.modelData.percent / 100); height: 5; radius: 2.5; color: battery.low ? Theme.danger : Theme.accent }
                            }
                            Words {
                                id: details
                                visible: text !== ""
                                width: parent.width
                                text: [battery.modelData.state, battery.modelData.health >= 0 ? qsTr("Health: it still holds %1% of what it did when new").arg(battery.modelData.health) : "", battery.modelData.cycles > 0 ? qsTr("Charge cycles: %1").arg(battery.modelData.cycles) : ""].filter(t => t).join(" · ")
                            }
                        }
                    }
                }
                Line {
                    visible: page.power.chargeLimit >= 0
                    name: qsTr("Charge up to")
                    about: qsTr("A battery that isn't kept full lasts for more years. The system asks for the password.")
                    Choice {
                        app: page.app
                        label: qsTr("Charge up to")
                        enabled: !page.power.busy
                        value: page.power.chargeLimit
                        items: [...new Set([100, 90, 80, 70, 60, value])].sort((a, b) => b - a).map(p => ({ name: p + "%", value: p }))
                        onChosen: value => page.power.setChargeLimit(value)
                    }
                }
                Line {
                    visible: page.power.canConserve
                    name: qsTr("Don't charge to the full")
                    about: qsTr("A battery that isn't kept full lasts for more years. The system asks for the password.")
                    Toggle { on: page.power.conserves; enabled: !page.power.busy; label: qsTr("Don't charge to the full"); onToggled: on => page.power.setConserves(on) }
                }
            }

            Heading { visible: profiles.visible; text: qsTr("Power profile") }
            Card {
                id: profiles
                visible: page.power.profiles.length > 1
                Grid {
                    id: grid
                    width: parent.width
                    columns: page.power.profiles.length
                    spacing: 10
                    Repeater {
                        model: page.power.profiles
                        Rectangle {
                            id: profile
                            required property var modelData
                            readonly property bool set: page.power.profile === modelData.id
                            function act() { page.power.setProfile(modelData.id); }
                            width: (grid.width - (grid.columns - 1) * grid.spacing) / grid.columns
                            height: Theme.px(74)
                            radius: 14
                            color: over.containsMouse ? Theme.hover : "transparent"
                            border.width: activeFocus || set ? 2 : 1
                            border.color: activeFocus ? Theme.text : set ? Theme.accent : Theme.line
                            activeFocusOnTab: true
                            Accessible.role: Accessible.RadioButton
                            Accessible.name: modelData.name
                            Accessible.checked: set
                            Accessible.onPressAction: act()
                            Keys.onSpacePressed: act()
                            Keys.onReturnPressed: act()
                            Keys.onLeftPressed: nextItemInFocusChain(false).forceActiveFocus()
                            Keys.onRightPressed: nextItemInFocusChain(true).forceActiveFocus()
                            Glyph { anchors.horizontalCenter: parent.horizontalCenter; y: Theme.px(14); name: profile.modelData.glyph; size: Theme.px(22); color: profile.set ? Theme.accent : Theme.dim }
                            Text { width: parent.width - 8; x: 4; y: Theme.px(44); horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; text: profile.modelData.name; color: Theme.text; font.pixelSize: Theme.px(13); font.weight: profile.set ? Font.DemiBold : Font.Normal }
                            MouseArea { id: over; anchors.fill: parent; hoverEnabled: true; onClicked: profile.act() }
                        }
                    }
                }
                Words { visible: text !== ""; width: parent.width; text: page.power.profileNote }
            }

            Card {
                visible: page.power.problem !== ""
                Words { width: parent.width; text: page.power.problem }
            }
            Repeater {
                model: page.power.problem === "" ? page.power.supplies : []
                Column {
                    id: supply
                    required property var modelData
                    property var now: page.power.settings(modelData.id)
                    Connections { target: page.power; function onChanged() { supply.now = page.power.settings(supply.modelData.id); } }
                    width: column.width
                    spacing: 10
                    function tell(what, value) { page.power.set(modelData.id, what, value); }
                    Heading { text: supply.modelData.name || qsTr("Screen and sleep") }
                    Card {
                        spacing: 12
                        Line { name: qsTr("The screen dims after"); Choice { app: page.app; label: qsTr("The screen dims after"); enabled: !page.power.busy; value: supply.now.dim ?? 0; items: page.lengths(value); onChosen: value => supply.tell("dim", value) } }
                        Line { name: qsTr("The screen goes off after"); Choice { app: page.app; label: qsTr("The screen goes off after"); enabled: !page.power.busy; value: supply.now.off ?? 0; items: page.lengths(value); onChosen: value => supply.tell("off", value) } }
                        Line {
                            id: sleeps
                            readonly property int action: supply.now.sleepAction ?? 0
                            visible: page.power.choices("sleep").length > 1
                            name: action === 2 ? qsTr("The computer hibernates after") : action === 8 ? qsTr("The computer turns off after") : qsTr("The computer sleeps after")
                            Choice { app: page.app; label: sleeps.name; enabled: !page.power.busy; value: supply.now.sleep ?? 0; items: page.lengths(value); onChosen: value => supply.tell("sleep", value) }
                        }
                        Line { visible: page.power.hasLid; name: qsTr("When the lid is closed"); Choice { app: page.app; label: qsTr("When the lid is closed"); enabled: !page.power.busy; value: supply.now.lid ?? 0; items: page.power.choices("lid"); onChosen: value => supply.tell("lid", value) } }
                        Line { visible: page.power.hasButton; name: qsTr("When the power button is pressed"); Choice { app: page.app; label: qsTr("When the power button is pressed"); enabled: !page.power.busy; value: supply.now.button ?? 0; items: page.power.choices("button"); onChosen: value => supply.tell("button", value) } }
                    }
                }
            }
            Flow {
                width: parent.width
                spacing: 8
                Link { app: page.app; page: "kcm_powerdevilprofilesconfig"; text: qsTr("All about power") }
                Link { app: page.app; page: "kcm_screenlocker"; text: qsTr("Screen Locking") }
            }
        }
    }
    Thumb { list: body }
}
