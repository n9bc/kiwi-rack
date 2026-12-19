// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// While a transmitting Audition (Manual TX or TUNE) runs, it takes over the window: what the
// radio is doing, a large countdown, and a click anywhere stops it (ADR 0014).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: overlay
    readonly property var tx: nicerack.auditionTx
    readonly property bool tune: tx.mode === "tune"
    readonly property string phase: tx.phase || "idle"
    readonly property bool active: nicerack.auditionRunning && tx.mode !== "listen"
    readonly property int seconds: tx.countdownMs >= 0 ? Math.ceil(tx.countdownMs / 1000) : -1
    // The radio is (or is about to be) on the air.
    readonly property bool onAir: phase === "keyed" || phase === "unkey" || (tune && phase === "waitKey")
    visible: active

    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0, 0, 0, 0.6)
    }
    // A click anywhere stops it.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onPressed: nicerack.stopAudition()
        onWheel: wheel => wheel.accepted = true
    }

    function headline() {
        switch (phase) {
        case "connecting": return "Connecting to the next Kiwis…"
        case "quiet": return "Listening to the frequency first…"
        case "rest": return "Resting the radio"
        case "waitKey": return tune ? "Keying TUNE…" : "KEY UP AND TALK NOW"
        case "keyed": return tune ? "TRANSMITTING TUNE" : "TALK — keep transmitting"
        case "unkey": return tune ? "Dropping TUNE…" : (tx.overrun ? "STILL KEYED — UNKEY NOW" : "UNKEY NOW")
        case "tail": return "Measuring what the Kiwis heard…"
        default: return "Audition"
        }
    }
    function detail() {
        switch (phase) {
        case "waitKey": return tune ? "" : "Key your radio and talk for " + Math.round((tx.burstMs || 5000) / 1000) + " s, with your callsign. Nice Rack does not key the radio for you."
        case "keyed": return tune ? "Nice Rack has your radio keyed at low drive." : "Unkey when the countdown ends."
        case "unkey": return tune ? "" : "Nice Rack never unkeys your radio itself."
        case "rest": return "Nothing is transmitted until the radio has rested."
        default: return ""
        }
    }

    Rectangle {
        id: card
        anchors.centerIn: parent
        width: Math.min(parent.width - 60, 640)
        height: column.implicitHeight + 48
        radius: 14
        color: "#1b1b1b"
        border.width: 3
        border.color: overlay.onAir ? "#ff453a" : (overlay.tune ? "#ff6b60" : "#ff9f0a")

        ColumnLayout {
            id: column
            anchors.fill: parent
            anchors.margins: 24
            spacing: 10

            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                implicitWidth: modeLabel.implicitWidth + 24
                implicitHeight: modeLabel.implicitHeight + 8
                radius: 6
                color: overlay.tune ? "#ff453a" : "#ff9f0a"
                Label {
                    id: modeLabel
                    anchors.centerIn: parent
                    text: overlay.tune ? "TUNE AUDITION · NICE RACK KEYS YOUR RADIO" : "MANUAL TX AUDITION · YOU KEY YOUR RADIO"
                    color: "black"
                    font.pixelSize: 13
                    font.bold: true
                }
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: overlay.headline()
                color: overlay.onAir ? "#ff6b60" : "white"
                font.pixelSize: 30
                font.bold: true
                SequentialAnimation on opacity {
                    running: overlay.phase === "unkey" && !overlay.tune
                    loops: Animation.Infinite
                    alwaysRunToEnd: true
                    NumberAnimation { to: 0.3; duration: 350 }
                    NumberAnimation { to: 1; duration: 350 }
                }
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                visible: overlay.seconds >= 0 && (overlay.phase === "keyed" || overlay.phase === "rest")
                text: overlay.seconds + " s"
                color: overlay.phase === "keyed" ? "#ff6b60" : "#d0d0d0"
                font.pixelSize: 64
                font.bold: true
            }
            ProgressBar {
                Layout.fillWidth: true
                visible: overlay.phase === "keyed"
                from: 0
                to: Math.max(overlay.tx.burstMs || 1, 1)
                value: Math.max(0, overlay.tx.countdownMs)
            }
            Label {
                Layout.fillWidth: true
                visible: text.length > 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: overlay.detail()
                color: "#d0d0d0"
                font.pixelSize: 14
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: "Kiwis " + nicerack.auditionDone + " of " + nicerack.auditionTotal +
                      "  ·  transmitted " + Math.round((overlay.tx.txUsedMs || 0) / 1000) + " of " +
                      Math.round((overlay.tx.txLimitMs || 60000) / 1000) + " s"
                color: "#9a9a9a"
                font.pixelSize: 13
            }
            Button {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                text: "STOP"
                font.pixelSize: 18
                font.bold: true
                implicitWidth: 180
                implicitHeight: 48
                onClicked: nicerack.stopAudition()
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: "Click anywhere or press Esc to stop"
                color: "#9a9a9a"
                font.pixelSize: 12
            }
        }
    }
}
