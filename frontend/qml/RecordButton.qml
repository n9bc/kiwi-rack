// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Off: dim. Armed: a red ring. Recording an Over: solid red, pulsing.
import QtQuick
import QtQuick.Controls

AbstractButton {
    id: button
    property bool armed: false
    property bool recording: false
    implicitWidth: 134
    implicitHeight: 44
    hoverEnabled: true
    ToolTip.visible: hovered
    ToolTip.text: armed ? "Every Over you transmit is recorded. Click to stop." : "Click to record every Over you transmit"
    Accessible.name: "Record, " + (recording ? "recording" : armed ? "armed" : "off")

    contentItem: Row {
        spacing: 10
        opacity: button.enabled ? 1 : 0.5
        Item {
            width: 42; height: 42
            Rectangle {
                anchors.fill: parent
                radius: 21
                color: "transparent"
                border.width: 4
                border.color: button.armed || button.recording ? "#ff3b30" : "#595959"
            }
            Rectangle {
                id: dot
                anchors.centerIn: parent
                width: button.recording ? 42 : 24
                height: width
                radius: width / 2
                color: button.recording ? "#ff3b30" : "#333333"
                SequentialAnimation on opacity {
                    running: button.recording
                    loops: Animation.Infinite
                    onRunningChanged: if (!running) dot.opacity = 1
                    NumberAnimation { from: 1; to: 0.4; duration: 630; easing.type: Easing.InOutSine }
                    NumberAnimation { from: 0.4; to: 1; duration: 630; easing.type: Easing.InOutSine }
                }
            }
        }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            width: 80
            spacing: 1
            Text { text: "RECORD"; color: "white"; font.pixelSize: 15; font.bold: true }
            Text {
                text: button.recording ? "Recording" : button.armed ? "Armed" : "Off"
                color: button.armed || button.recording ? "#ff3b30" : "#9a9a9a"
                font.pixelSize: 12
            }
        }
    }
}
