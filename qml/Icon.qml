// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// An icon of the desktop's theme.
Image {
    property string name
    property real size: Theme.px(22)
    width: size
    height: size
    fillMode: Image.PreserveAspectFit
    sourceSize: Qt.size(Math.round(size * Screen.devicePixelRatio), Math.round(size * Screen.devicePixelRatio))
    source: name === "" ? "" : Theme.icon(name)
}
