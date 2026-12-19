// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// A labelled key in the top bar, in AUDITION's style: a tinted rounded box with bold capitals.
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: button
    property color tint: "#32c8e6"
    /// Lit: the key's job is running (a replay playing, say).
    property bool lit: false
    property string tip
    /// A narrow window: smaller type and padding.
    property bool compact: false
    hoverEnabled: true
    ToolTip.visible: hovered && tip.length > 0
    ToolTip.text: tip
    ToolTip.delay: 400
    Accessible.name: text
    implicitHeight: 38
    implicitWidth: label.implicitWidth + (compact ? 18 : 28)
    background: Rectangle {
        radius: 8
        color: Qt.rgba(button.tint.r, button.tint.g, button.tint.b, button.lit ? 0.55 : button.down ? 0.4 : button.hovered ? 0.32 : 0.22)
        border.color: button.tint
        border.width: 1.5
        opacity: button.enabled ? 1 : 0.5
    }
    contentItem: Text {
        id: label
        text: button.text
        color: "white"
        opacity: button.enabled ? 1 : 0.5
        font.pixelSize: button.compact ? 13 : 15
        font.bold: true
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
