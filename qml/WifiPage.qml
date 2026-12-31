// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Wi-Fi and the network cable.
Body {
    id: page
    readonly property var net: app.network
    function isNear(n) { return n.strength >= 0 || n.connected || n.busy; }
    readonly property var near: net.wifi.filter(n => isNear(n))
    readonly property var far: net.wifi.filter(n => !isNear(n))
    property bool allFar: false
    Component.onCompleted: if (net.wifiOn) net.scan()
    Connections { target: page.net; function onChanged() { if (page.net.wifiOn && page.net.hasWifi && !page.scanned) { page.scanned = true; page.net.scan(); } } }
    property bool scanned: false

    function says(n) {
        if (n.failed)
            return qsTr("It didn't work. Is it near, and is the password right?");
        if (n.busy)
            return n.connected ? qsTr("Disconnecting…") : qsTr("Connecting…");
        if (n.connected)
            return net.internet === "portal" ? qsTr("Connected. It wants you to sign in, in the browser") : net.internet === "limited" ? qsTr("Connected, without internet") : qsTr("Connected") + (n.address ? " · " + n.address : "");
        return n.security === "open" ? (n.known ? qsTr("Saved") + " · " : "") + (n.strength >= 0 ? qsTr("Open, without a password") : "") : n.known ? qsTr("Saved") : n.security === "other" ? qsTr("With an account") : "";
    }
    function speed(mb) { return mb >= 1000 ? qsTr("%1 Gb/s").arg((mb / 1000).toLocaleString(Qt.locale(), "f", mb % 1000 ? 1 : 0)) : qsTr("%1 Mb/s").arg(mb); }
    function menu(n, button) {
        const all = [{ name: n.connected ? qsTr("Disconnect") : qsTr("Connect"), glyph: n.connected ? "close" : "wifi", act: () => net.toggleWifi(n.name) }];
        if (n.canShare)
            all.push({ name: qsTr("Share…"), glyph: "qr-code", act: () => net.share(n.name) });
        if (n.known)
            all.push({ name: qsTr("Forget"), glyph: "delete", danger: true, line: true, act: () => app.ask({ title: n.name, glyph: "delete", does: qsTr("Forget"), text: qsTr("Its password is gone then. To use this network again, it has to be typed again."), act: () => net.forgetWifi(n.name) }) });
        app.menu(button, all);
    }

    Card {
        visible: !page.net.available
        Words { width: parent.width; text: qsTr("NetworkManager doesn't answer. Without it, Plasma can't set up the network.") }
    }
    Card {
        visible: page.net.hasWifi
        Line {
            name: qsTr("Wi-Fi")
            about: page.net.wifiBlocked ? qsTr("A switch or a key on the computer keeps it off.") : ""
            Toggle { on: page.net.wifiOn; enabled: !page.net.wifiBlocked; label: qsTr("Wi-Fi"); onToggled: on => page.net.setWifiOn(on) }
        }
    }
    Item {
        visible: page.net.hasWifi && page.net.wifiOn
        width: parent.width
        height: Theme.px(30)
        Heading { anchors.verticalCenter: parent.verticalCenter; topPadding: 0; text: qsTr("Networks nearby") }
        GlyphButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } glyph: "sync"; spinning: page.net.scanning; label: qsTr("Look again"); onClicked: page.net.scan() }
    }
    Card {
        visible: page.net.hasWifi && page.net.wifiOn
        spacing: 2
        Words { visible: page.near.length === 0; width: parent.width; text: page.net.scanning ? qsTr("Looking for networks…") : qsTr("No network is in reach.") }
        Rows {
            id: nearRows
            all: page.near
            Entry {
                id: network
                required property string which
                readonly property var modelData: nearRows.now[which] ?? ({})
                name: modelData.name
                about: page.says(modelData)
                on: modelData.connected
                busy: modelData.busy
                bad: modelData.failed
                more: modelData.known
                does: modelData.connected ? qsTr("Disconnect") : qsTr("Connect")
                onOpened: page.net.toggleWifi(modelData.name)
                onMenu: button => page.menu(modelData, button)
                Bars { strength: network.modelData.strength; locked: network.modelData.security !== "open" }
                extra: GlyphButton { visible: network.modelData.connected && network.modelData.canShare; glyph: "qr-code"; label: qsTr("Share…"); onClicked: page.net.share(network.modelData.name) }
            }
        }
    }
    Heading { visible: far.visible; text: qsTr("Saved, not in reach") }
    Card {
        id: far
        visible: page.net.hasWifi && page.net.wifiOn && page.far.length > 0
        spacing: 2
        Rows {
            id: farRows
            all: page.allFar ? page.far : page.far.slice(0, 4)
            Entry {
                required property string which
                readonly property var modelData: farRows.now[which] ?? ({})
                name: modelData.name
                more: true
                does: qsTr("More")
                onOpened: page.menu(modelData, this)
                onMenu: button => page.menu(modelData, button)
                Glyph { anchors.centerIn: parent; name: "wifi"; size: Theme.px(18); color: Theme.faint }
            }
        }
        PillButton { visible: page.far.length > 4; text: page.allFar ? qsTr("Fewer") : qsTr("All %1").arg(page.far.length); onClicked: page.allFar = !page.allFar }
    }

    Heading { visible: cables.visible; text: qsTr("Cable") }
    Card {
        id: cables
        visible: page.net.wired.length > 0
        spacing: 2
        Rows {
            id: portRows
            all: page.net.wired
            key: "path"
            Entry {
                id: port
                required property string which
                readonly property var modelData: portRows.now[which] ?? ({})
                name: page.net.wired.length > 1 ? qsTr("Cable (%1)").arg(modelData.name) : qsTr("Cable")
                on: modelData.connected
                busy: modelData.busy
                bad: modelData.failed
                about: !modelData.plugged ? qsTr("Nothing is plugged in") : modelData.failed ? qsTr("It didn't work.") : modelData.busy ? (modelData.connected ? qsTr("Disconnecting…") : qsTr("Connecting…"))
                    : modelData.connected ? [qsTr("Connected"), modelData.speed > 0 ? page.speed(modelData.speed) : "", modelData.address, page.net.internet === "limited" && page.net.way === "wired" ? qsTr("without internet") : ""].filter(t => t).join(" · ") : qsTr("Plugged in, not in use")
                does: modelData.connected ? qsTr("Disconnect") : qsTr("Connect")
                enabled: modelData.plugged
                onOpened: page.net.toggleWired(modelData.path)
                Glyph { anchors.centerIn: parent; name: "lan"; size: Theme.px(19); color: port.modelData.connected ? Theme.accent : Theme.dim }
            }
        }
    }
    Words { visible: page.net.available && !page.net.hasWifi && page.net.wired.length === 0; width: parent.width; text: qsTr("This computer has no network adapter that NetworkManager knows.") }
    Flow {
        width: parent.width
        spacing: 8
        Link { app: page.app; page: "kcm_networkmanagement"; text: qsTr("VPN and all about the networks") }
        Link { app: page.app; page: "kcm_proxy"; text: qsTr("Proxy") }
    }
}
