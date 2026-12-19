// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// One step of a live checklist (Set up Nice Rack, Audio Check): a light that turns green once the
// step is done, what to do, and a button for it.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: step
    property int number
    property bool done
    /// Not reached yet: dimmed until the steps before it are done.
    property bool waiting: false
    /// Optional: shown amber when not done, as advice rather than a must.
    property bool optional: false
    property string title
    property string detail
    property string action
    property bool actionEnabled: true
    signal acted()
    Layout.fillWidth: true
    spacing: 12
    opacity: waiting ? 0.45 : 1
    readonly property color ring: done ? "#30d158" : optional ? "#ff9f0a" : "#32c8e6"
    Rectangle {
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 2
        width: 26; height: 26; radius: 13
        color: step.done ? "#30d158" : "transparent"
        border.color: step.ring
        border.width: 1.5
        Text {
            anchors.centerIn: parent
            text: step.done ? "✓" : step.number
            color: step.done ? "#0d1716" : step.ring
            font.pixelSize: 13
            font.bold: true
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        Label { text: step.title; color: "white"; font.pixelSize: 15; font.bold: true; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Label {
            Layout.fillWidth: true
            text: step.detail
            visible: text.length > 0
            wrapMode: Text.WordWrap
            textFormat: Text.StyledText
            color: "#c8c8c8"
            font.pixelSize: 13
            linkColor: "#32c8e6"
            onLinkActivated: link => Qt.openUrlExternally(link)
        }
    }
    Button {
        Layout.alignment: Qt.AlignTop
        visible: step.action.length > 0
        enabled: step.actionEnabled && !step.waiting
        text: step.action
        onClicked: step.acted()
    }
}
