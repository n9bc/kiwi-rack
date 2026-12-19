// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// "How do I sound?": one window that walks through an Audio Check. Radio connected, a mode Nice
// Rack can hear, stations in the rack (AUDITION if not), Mute on TX, RECORD armed; then you key up
// and talk while it times the Over, and it ends with which Kiwis heard you and how well, each with
// a play button. It only puts existing commands in order. Nice Rack never keys the radio here: you
// do. The one exception anywhere is a TUNE Audition, and only if you chose TUNE yourself.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: check
    modal: false
    focus: true
    width: Math.min(660, parent ? parent.width - 40 : 660)
    height: Math.min(implicitHeight, parent ? parent.height - 40 : implicitHeight)
    anchors.centerIn: Overlay.overlay
    padding: 22
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: "#1e1e1e"; radius: 10; border.color: "#3a3a3a" }

    /// Asks Main to open Settings.
    signal settingsWanted()

    readonly property string docs: "https://github.com/n9bc/kiwi-rack/blob/main/docs/"
    /// 15 to 20 seconds is what the Hearing test wants; under about 8 it may miss you.
    readonly property int shortOverSeconds: 8

    // How a pressed AUDITION gets a signal. Builds with transmitting Auditions report it as
    // auditionTx.mode ("listen", "manual", "tune"); without them Audition only listens.
    readonly property string auditionMode: nicerack.auditionTx !== undefined && nicerack.auditionTx.mode ? nicerack.auditionTx.mode : "listen"

    readonly property int receiving: {
        let n = 0
        for (const r of nicerack.radioInfo) if (r && r.dbm && r.dbm.length > 0) ++n
        return n
    }
    readonly property bool modeOk: nicerack.radioConnected && nicerack.vfoText.length > 0 && nicerack.modeSupported
    /// Steps 1-3 and 5 must be done before talking; Mute on TX is advice.
    readonly property bool ready: nicerack.engineRunning && nicerack.radioConnected && modeOk && receiving > 0 && nicerack.armed

    // The Over this check waits for: the last saved Over's folder when it started, and the key-up.
    property string baseline: ""
    property real keyedSince: 0
    property real seconds: 0
    property real lastOverSeconds: 0
    property bool waitingForSave: false
    property var report: []
    readonly property bool gotOver: nicerack.lastOverFolder.length > 0 && nicerack.lastOverFolder !== baseline
    /// The radio is keyed for an Over (not a tune, not an Audition's burst).
    readonly property bool talking: nicerack.keyed && !nicerack.tuneOn && !nicerack.auditionRunning

    function restart() {
        baseline = nicerack.lastOverFolder
        report = []
        seconds = 0
        lastOverSeconds = 0
        waitingForSave = false
        nicerack.stopPlayback()
    }
    onAboutToShow: restart()
    onClosed: if (nicerack.playingFile.length > 0) nicerack.stopPlayback()

    onTalkingChanged: {
        if (!visible || gotOver) return
        if (talking) {
            keyedSince = Date.now()
            seconds = 0
        } else if (keyedSince > 0) {
            lastOverSeconds = (Date.now() - keyedSince) / 1000
            keyedSince = 0
            waitingForSave = nicerack.armed
        }
    }
    onGotOverChanged: {
        if (!gotOver) return
        report = nicerack.lastOverReport()
        waitingForSave = false
        // Opened mid-Over: the Recordings' own length, less the tail kept after unkey.
        if (lastOverSeconds <= 0 && report.length > 0) lastOverSeconds = Math.max(0, report[0].seconds - 2)
    }
    Timer {
        interval: 200
        repeat: true
        running: check.visible && check.talking && check.keyedSince > 0
        onTriggered: check.seconds = (Date.now() - check.keyedSince) / 1000
    }

    readonly property int heardCount: { let n = 0; for (const r of report) if (r.heard) ++n; return n }

    function snrText(r) {
        if (r.snrDb === undefined || r.snrDb === null) return ""
        const db = Math.round(r.snrDb)
        const how = db >= 20 ? "strong, easy copy" : db >= 10 ? "good copy" : db >= 5 ? "weak but there" : "barely there"
        return db + " dB over the noise (" + how + ")"
    }

    // The Hearing test's reasons (HearingMeter.cpp), in plain words.
    function whyNot(r) {
        switch (r.reason) {
        case "below the threshold":
            return r.snrDb === undefined || r.snrDb === null || r.snrDb < 1 ? "Your signal didn't stand out from the noise"
                   : "Only " + Math.round(r.snrDb) + " dB over the noise; the Hearing test needs " + Math.round(r.thresholdDb)
        case "only brief bursts, not the whole Over": return "Only heard in brief bursts, not for the whole Over"
        case "still there after unkey: another station": return "Something was still there after you unkeyed: probably another station"
        case "busy frequency and nothing after unkey to confirm": return "The frequency was busy, and nothing after unkey could confirm it was you"
        case "no audio": return "No audio from this Kiwi during the Over"
        default: return r.reason ? r.reason : "Not heard"
        }
    }

    contentItem: ScrollView {
        contentWidth: availableWidth
        clip: true
        ColumnLayout {
            width: parent.width
            spacing: 14

            Label {
                text: "Audio Check: how do I sound?"
                font.pixelSize: 22
                font.bold: true
                color: "white"
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#c8c8c8"
                font.pixelSize: 13
                text: "Each step turns green when it's done. Then you key up and talk, and Nice Rack shows which Kiwis heard you and lets you listen to yourself. It never keys your radio for you."
            }

            SetupStep {
                number: 1
                done: nicerack.radioConnected
                title: "Your radio is connected"
                detail: done ? "Nice Rack follows your SDR program over TCI."
                             : "Turn the TCI server on in your SDR program. Nice Rack looks for it at " + (nicerack.settings.tci || "ws://127.0.0.1:40001") + "."
                action: done ? "" : "Settings…"
                onActed: check.settingsWanted()
            }
            SetupStep {
                number: 2
                done: check.modeOk
                waiting: !nicerack.radioConnected
                title: "Your radio is in USB, LSB, CW or AM"
                detail: done ? "It's in " + nicerack.modeText + "."
                             : nicerack.radioConnected ? "Your radio is in " + nicerack.modeText.split(":")[0] + ". Switch it to USB, LSB, CW or AM on the radio: Nice Rack doesn't change your mode."
                                                       : "Nice Rack reads the mode from your radio."
            }
            SetupStep {
                number: 3
                done: check.receiving > 0
                waiting: !check.modeOk
                title: "The rack has stations on your frequency"
                detail: (done ? check.receiving + " of 6 radios are receiving. " : "")
                        + (check.auditionMode === "tune" ? "AUDITION is set to <b>TUNE</b>: it keys your radio's tune carrier, as you chose in Settings."
                           : check.auditionMode === "manual" ? "AUDITION is set to <b>Manual TX</b>: it tells you when to key up and unkey."
                           : "AUDITION listens only: it transmits nothing.")
                action: nicerack.auditionRunning ? "Audition " + nicerack.auditionDone + "/" + nicerack.auditionTotal
                        : check.auditionMode === "tune" ? "Run AUDITION (TUNE)"
                        : check.auditionMode === "manual" ? "Run AUDITION (Manual TX)" : "Run AUDITION"
                actionEnabled: nicerack.engineRunning && !nicerack.auditionRunning
                onActed: nicerack.audition()
            }
            SetupStep {
                number: 4
                done: nicerack.muteOnTx
                optional: true
                waiting: !check.modeOk
                title: "Mute on TX is on (advised)"
                detail: done ? "You won't hear the rack while you talk. Recordings carry on."
                             : "So you don't hear the Kiwis, and a delayed copy of yourself, while you talk."
                action: done ? "" : "Turn on"
                actionEnabled: nicerack.engineRunning
                onActed: nicerack.setMuteOnTx(true)
            }
            SetupStep {
                number: 5
                done: nicerack.armed
                waiting: !check.modeOk
                title: "RECORD is armed"
                detail: "Every radio records your Over, and the Hearing test keeps the ones that really heard you."
                action: done ? "" : "Arm RECORD"
                actionEnabled: nicerack.engineRunning
                onActed: nicerack.toggleArm()
            }
            SetupStep {
                id: talkStep
                number: 6
                done: check.gotOver
                waiting: !check.ready && !check.gotOver
                title: check.talking ? "On the air: " + Math.floor(check.seconds) + " s" : "Key up, identify and talk for 15 to 20 seconds"
                detail: {
                    if (check.gotOver) return "Your Over was about " + Math.round(check.lastOverSeconds) + " s. The report is below."
                    if (nicerack.keyed && nicerack.tuneOn) return "That's TUNE. A tune carrier isn't an Over and isn't recorded: key up with your microphone or key instead."
                    if (nicerack.auditionRunning) return "Wait for AUDITION to finish first."
                    if (check.talking)
                        return check.seconds < 15 ? "Keep going: give your callsign and talk normally. Unkey at 15 to 20 seconds."
                                                  : "That's enough: unkey now."
                    if (check.waitingForSave) return "Saving the Recordings and testing who heard you…"
                    return "Use your own PTT, foot switch or key. Give your callsign. Nice Rack times the Over and never keys your radio."
                }
            }
            ProgressBar {
                Layout.fillWidth: true
                Layout.leftMargin: 38
                visible: check.talking
                from: 0
                to: 20
                value: Math.min(check.seconds, 20)
            }
            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 38
                visible: !check.talking && check.lastOverSeconds > 0 && check.lastOverSeconds < check.shortOverSeconds
                wrapMode: Text.WordWrap
                color: "#ff9f0a"
                font.pixelSize: 13
                text: "That Over was only " + check.lastOverSeconds.toFixed(1) + " s. The Hearing test needs about 15 seconds to be sure; under 8 it may say a Kiwi didn't hear you when it did."
            }

            // The report: every radio, heard ones first, each with a play button.
            ColumnLayout {
                Layout.fillWidth: true
                visible: check.gotOver
                spacing: 8
                Rectangle { Layout.fillWidth: true; height: 1; color: "#3a3a3a" }
                Label {
                    text: check.report.length === 0 ? "This Over has no Recordings"
                          : check.heardCount === 0 ? "No Kiwi heard you this time"
                          : "Heard by " + check.heardCount + " of " + check.report.length + " Kiwis"
                    color: check.heardCount > 0 ? "#30d158" : "#ff9f0a"
                    font.pixelSize: 18
                    font.bold: true
                }
                Label {
                    Layout.fillWidth: true
                    visible: check.heardCount === 0 && check.report.length > 0
                    wrapMode: Text.WordWrap
                    color: "#c8c8c8"
                    font.pixelSize: 13
                    text: "Try more power, a quieter band, or AUDITION again to find Kiwis that hear your frequency better. Play a Recording to hear what the Kiwi heard."
                }
                Repeater {
                    model: check.report
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 10
                        Label {
                            text: modelData.heard ? "✓" : "✗"
                            color: modelData.heard ? "#30d158" : "#8c8c8c"
                            font.pixelSize: 16
                            font.bold: true
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            Label { text: modelData.name; color: "white"; font.pixelSize: 14; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true }
                            Label {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: "#9a9a9a"
                                font.pixelSize: 12
                                text: modelData.heard ? check.snrText(modelData)
                                      : check.whyNot(modelData)
                            }
                        }
                        Button {
                            text: nicerack.playingFile === modelData.file ? "■ Stop" : "▶ Play"
                            onClicked: nicerack.playRecording(modelData.file)
                            ToolTip.visible: hovered
                            ToolTip.text: "Hear yourself as this Kiwi heard you"
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    textFormat: Text.StyledText
                    font.pixelSize: 12
                    color: "#9a9a9a"
                    linkColor: "#32c8e6"
                    text: "<a href=\"" + check.docs + "walkthrough.md#audio-check\">More about the Audio Check</a>"
                    onLinkActivated: link => Qt.openUrlExternally(link)
                }
                Button {
                    visible: check.gotOver
                    text: "Open folder"
                    onClicked: nicerack.openLastOver()
                }
                Button {
                    visible: check.gotOver
                    text: "Check again"
                    onClicked: check.restart()
                }
                Button {
                    text: "Close"
                    highlighted: check.gotOver
                    onClicked: check.close()
                }
            }
        }
    }
}
