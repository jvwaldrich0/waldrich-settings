// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// A picture in small that fills its place, with round corners.
Image {
    property url picture
    property real radius: 10
    readonly property string path: decodeURIComponent(picture.toString().replace("file://", ""))
    readonly property real ratio: Screen.devicePixelRatio
    asynchronous: true
    sourceSize: Qt.size(Math.round(width * ratio), Math.round(height * ratio))
    source: path === "" || width <= 0 || height <= 0 ? "" : "image://small/" + Math.round(radius * ratio) + "/" + encodeURIComponent(path)
}
