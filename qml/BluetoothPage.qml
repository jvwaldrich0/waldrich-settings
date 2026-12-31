// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Bluetooth: what is paired, and pairing something new.
Body {
    id: page
    readonly property var blue: app.bluetooth
    function glyph(icon) {
        return /audio-card|speaker/.test(icon) ? "music-note" : /headset|headphone|audio/.test(icon) ? "headphones" : /mouse|pointing/.test(icon) ? "mouse" : /keyboard/.test(icon) ? "keyboard" : /phone/.test(icon) ? "smartphone" : /gaming|joystick/.test(icon) ? "sports-esports" : /computer|laptop/.test(icon) ? "monitor" : "bluetooth";
    }
    function menu(d, button) {
        app.menu(button, [{ name: d.connected ? qsTr("Disconnect") : qsTr("Connect"), glyph: d.connected ? "close" : "bluetooth", act: () => blue.toggle(d.path) },
            { name: qsTr("Forget"), glyph: "delete", danger: true, line: true, act: () => app.ask({ title: d.name, glyph: "delete", does: qsTr("Forget"), text: qsTr("To use this device again, it has to be paired again."), act: () => blue.forget(d.path) }) }]);
    }
    Card {
        visible: !page.blue.available
        Words { width: parent.width; text: page.blue.known ? qsTr("This computer has no Bluetooth, or the service for it (bluetooth.service) doesn't run.") : qsTr("Asking…") }
    }
    Card {
        visible: page.blue.available
        Line { name: qsTr("Bluetooth"); Toggle { on: page.blue.powered; label: qsTr("Bluetooth"); onToggled: on => page.blue.setPowered(on) } }
        Line {
            visible: page.blue.powered
            name: qsTr("Visible to others")
            about: qsTr("For three minutes, as “%1”. Only needed when the other device looks for this one.").arg(page.blue.hostName)
            Toggle { on: page.blue.discoverable; label: qsTr("Visible to others"); onToggled: on => page.blue.setDiscoverable(on) }
        }
    }
    Heading { visible: paired.visible; text: qsTr("Your devices") }
    Card {
        id: paired
        visible: page.blue.powered && page.blue.paired.length > 0
        spacing: 2
        Rows {
            id: pairedRows
            all: page.blue.paired
            key: "path"
            Entry {
                id: device
                required property string which
                readonly property var modelData: pairedRows.now[which] ?? ({})
                name: modelData.name
                on: modelData.connected
                busy: modelData.busy
                bad: modelData.failed
                more: true
                about: modelData.failed ? qsTr("It didn't answer. Is it on and near?") : modelData.busy ? (modelData.connected ? qsTr("Disconnecting…") : qsTr("Connecting…")) : modelData.connected ? qsTr("Connected") : qsTr("Not connected")
                does: modelData.connected ? qsTr("Disconnect") : qsTr("Connect")
                onOpened: page.blue.toggle(modelData.path)
                onMenu: button => page.menu(modelData, button)
                Glyph { anchors.centerIn: parent; name: page.glyph(device.modelData.icon); size: Theme.px(19); color: device.modelData.connected ? Theme.accent : Theme.dim }
                extra: Text { visible: device.modelData.battery >= 0; anchors.verticalCenter: parent.verticalCenter; text: device.modelData.battery + "%"; color: device.modelData.battery <= 10 ? Theme.danger : Theme.dim; font.pixelSize: Theme.px(12); Accessible.role: Accessible.StaticText; Accessible.name: qsTr("Battery") + " " + text }
            }
        }
    }
    Heading { visible: fresh.visible; text: qsTr("Pair a new one") }
    Card {
        id: fresh
        visible: page.blue.powered
        spacing: 6
        Words { width: parent.width; text: qsTr("Put the device in its pairing mode first: often a button that you hold until a light blinks.") }
        Rows {
            id: nearRows
            all: page.blue.nearby
            key: "path"
            Entry {
                id: found
                required property string which
                readonly property var modelData: nearRows.now[which] ?? ({})
                name: modelData.name
                busy: modelData.busy
                bad: modelData.failed
                about: modelData.failed ? qsTr("Pairing didn't work. Is it still in its pairing mode?") : modelData.busy ? qsTr("Pairing…") : ""
                does: qsTr("Pair")
                onOpened: page.blue.pairDevice(modelData.path)
                Glyph { anchors.centerIn: parent; name: page.glyph(found.modelData.icon); size: Theme.px(19); color: Theme.dim }
            }
        }
        PillButton { glyph: page.blue.scanning ? "close" : "search"; text: page.blue.scanning ? qsTr("Stop looking") : qsTr("Look for devices"); onClicked: page.blue.scanning ? page.blue.stopScan() : page.blue.scan() }
        Words { visible: page.blue.scanning && page.blue.nearby.length === 0; width: parent.width; text: qsTr("Looking for devices…") }
    }
    Flow { width: parent.width; Link { app: page.app; page: "kcm_bluetooth"; text: qsTr("All about Bluetooth") } }
}
