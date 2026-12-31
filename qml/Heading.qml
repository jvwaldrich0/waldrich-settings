// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick

// Over a card.
Text {
    color: Theme.dim
    topPadding: 8
    textFormat: Text.PlainText
    font.pixelSize: Theme.px(12)
    font.weight: Font.DemiBold
    Accessible.role: Accessible.Heading
    Accessible.name: text
}
