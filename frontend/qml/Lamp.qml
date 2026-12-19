// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
import QtQuick
import QtQuick.Controls

Row {
    id: lamp
    property bool on: false
    property string text
    /// A narrow window: a one-word label (the colour says the rest), the whole sentence on hover.
    property string shortText
    property bool compact: false
    spacing: 7
    Rectangle {
        width: 10; height: 10; radius: 5
        anchors.verticalCenter: parent.verticalCenter
        color: lamp.on ? "#30d158" : "#ff453a"
    }
    Text {
        text: lamp.compact && lamp.shortText.length > 0 ? lamp.shortText : lamp.text
        color: "white"
        font.pixelSize: 13
        font.weight: Font.Medium
        HoverHandler { id: hover; enabled: lamp.compact }
        ToolTip.visible: hover.hovered
        ToolTip.text: lamp.text
    }
}
