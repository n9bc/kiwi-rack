// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
import QtQuick

Row {
    id: lamp
    property bool on: false
    property string text
    spacing: 7
    Rectangle {
        width: 10; height: 10; radius: 5
        anchors.verticalCenter: parent.verticalCenter
        color: lamp.on ? "#30d158" : "#ff453a"
    }
    Text { text: lamp.text; color: "white"; font.pixelSize: 13; font.weight: Font.Medium }
}
