// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Settings: the callsign every Kiwi owner sees, your grid square, the radio program's address, the
// Hearing test's threshold and where Audition looks. Saved to rack.json, so no file editing.
// On a first run it opens by itself: Nice Rack connects to no Kiwi until a callsign is set.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: dialog
    modal: true
    focus: true
    width: 620
    anchors.centerIn: Overlay.overlay
    padding: 22
    closePolicy: nicerack.callsignSet ? Popup.CloseOnEscape | Popup.CloseOnPressOutside : Popup.NoAutoClose
    background: Rectangle { color: "#1e1e1e"; radius: 10; border.color: "#3a3a3a" }

    readonly property bool firstRun: !nicerack.callsignSet

    // Fills the fields from the engine's settings each time the window opens.
    onAboutToShow: {
        const s = nicerack.settings
        callsign.text = s.callsign || ""
        homeGrid.text = s.homeGrid || ""
        tci.text = s.tci || "ws://127.0.0.1:40001"
        radioKind.currentIndex = Math.max(0, dialog.radioKinds.indexOf(s.radio || "tci"))
        flexAddress.text = s.flexAddress || ""
        hamlibAddress.text = s.hamlibAddress || "127.0.0.1:4532"
        threshold.value = Math.round(s.hearingThresholdDb || 15)
        region.currentIndex = Math.max(0, ["us", "au", "world"].indexOf(s.region || "us"))
        areaGrid.text = s.auditionGrid || ""
        radius.value = Math.round(s.auditionRadiusMiles || 0)
        spread.value = Math.round(s.auditionSpreadMiles || 0)
        txMode.currentIndex = Math.max(0, dialog.txModes.indexOf(s.auditionTx || "listen"))
        burst.value = s.auditionBurstSeconds || 5
        drive.value = s.tuneDrivePercent || 10
        callsign.forceActiveFocus()
    }

    readonly property var txModes: ["listen", "manual", "tune"]
    readonly property var radioKinds: ["tci", "flex", "hamlib"]
    // Hamlib has no tune carrier, so TUNE Audition is offered only for TCI and Flex.
    readonly property bool canTune: radioKind.currentIndex !== 2

    function save() {
        const values = {
            "callsign": callsign.text.trim().toUpperCase(),
            "homeGrid": homeGrid.text.trim(),
            "tci": tci.text.trim(),
            "flexAddress": flexAddress.text.trim(),
            "hamlibAddress": hamlibAddress.text.trim(),
            "radio": dialog.radioKinds[radioKind.currentIndex],
            "hearingThresholdDb": threshold.value,
            "region": ["us", "au", "world"][region.currentIndex],
            "auditionGrid": areaGrid.text.trim(),
            "auditionRadiusMiles": radius.value,
            "auditionSpreadMiles": spread.value,
            "auditionTx": dialog.txModes[Math.max(0, !dialog.canTune && txMode.currentIndex === 2 ? 1 : txMode.currentIndex)],
            "auditionBurstSeconds": burst.value,
            "tuneDrivePercent": drive.value
        }
        close()
        // TUNE keys the radio: the first time, it is confirmed before anything is saved.
        if (values.auditionTx === "tune" && !nicerack.settings.tuneConfirmed) tuneConfirmDialog.ask(values)
        else nicerack.saveSettings(values)
    }

    TuneConfirmDialog {
        id: tuneConfirmDialog
        onConfirmed: values => nicerack.saveSettings(values)
    }

    component Note: Label {
        Layout.fillWidth: true
        Layout.columnSpan: 2
        wrapMode: Text.WordWrap
        color: "#9a9a9a"
        font.pixelSize: 12
    }
    component Heading: Label {
        Layout.columnSpan: 2
        Layout.topMargin: 8
        font.pixelSize: 15
        font.bold: true
    }

    contentItem: ColumnLayout {
        spacing: 10
        Label {
            text: dialog.firstRun ? "Welcome to Nice Rack" : "Settings"
            font.pixelSize: 22
            font.bold: true
        }
        Label {
            visible: dialog.firstRun
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "Every KiwiSDR owner sees your callsign in their list of listeners. Nice Rack connects to no Kiwi until you set yours. Then press AUDIO CHECK in the top bar to find out how you sound."
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 14
            rowSpacing: 8

            Label { text: "Callsign" }
            TextField {
                id: callsign
                Layout.fillWidth: true
                placeholderText: "Your callsign"
                maximumLength: 20
                onAccepted: if (dialog.canSave) dialog.save()
            }
            Label { text: "Grid square" }
            TextField {
                id: homeGrid
                Layout.fillWidth: true
                placeholderText: "For distances, e.g. EN52"
                maximumLength: 8
            }
            Note { text: "Your Maidenhead locator gives the station picker its distances and Area Audition its centre." }

            Label { text: "Your radio" }
            ComboBox {
                id: radioKind
                Layout.fillWidth: true
                model: ["SDR program over TCI (Lyra, Thetis, ExpertSDR…)", "FlexRadio (SmartSDR)", "Other rigs through Hamlib (rigctld)"]
            }
            Label { text: "TCI address"; visible: radioKind.currentIndex === 0 }
            TextField {
                id: tci
                visible: radioKind.currentIndex === 0
                Layout.fillWidth: true
                placeholderText: "ws://127.0.0.1:40001"
            }
            Label { text: "Radio address"; visible: radioKind.currentIndex === 1 }
            TextField {
                id: flexAddress
                visible: radioKind.currentIndex === 1
                Layout.fillWidth: true
                placeholderText: "Empty: find it on the network"
            }
            Label { text: "rigctld"; visible: radioKind.currentIndex === 2 }
            TextField {
                id: hamlibAddress
                visible: radioKind.currentIndex === 2
                Layout.fillWidth: true
                placeholderText: "127.0.0.1:4532"
            }
            Note {
                text: [
                    "Turn the TCI server on in your SDR program. Nice Rack follows its frequency, mode and transmit state, and the faces' dials tune it.",
                    "Nice Rack talks to the radio itself over your network (TCP 4992) and follows the active slice. SmartSDR can stay open; no SmartSDR CAT needed.",
                    "Start rigctld for your Icom, Yaesu, Kenwood or Elecraft. Nice Rack asks it for frequency, mode and PTT four times a second. TUNE Audition isn't available this way."
                ][radioKind.currentIndex]
                    + (nicerack.radioConnected && nicerack.settings.radio === dialog.radioKinds[radioKind.currentIndex] && nicerack.settings.radioDescription
                       ? " Connected: " + nicerack.settings.radioDescription + "." : "")
            }
            Label { text: "Hearing test" }
            RowLayout {
                SpinBox {
                    id: threshold
                    from: 3
                    to: 40
                    editable: true
                }
                Label { text: "dB over the noise counts as heard"; color: "#9a9a9a" }
            }

            Heading { text: "Audition" }
            Label { text: "Transmit" }
            ComboBox {
                id: txMode
                Layout.fillWidth: true
                model: dialog.canTune ? ["Listen only: never transmits", "Manual TX: you key and talk", "TUNE: Nice Rack keys your radio"]
                                      : ["Listen only: never transmits", "Manual TX: you key and talk"]
            }
            Note {
                color: txMode.currentIndex === 0 ? "#9a9a9a" : txMode.currentIndex === 1 ? "#ff9f0a" : "#ff6b60"
                text: [
                    "AUDITION compares the Kiwis on whatever is already on your frequency. Nothing is transmitted. Automatic Auditions always work this way.",
                    "AUDITION connects the Kiwis, then tells you when to key and talk, with a countdown, and measures how each Kiwi hears you. Nice Rack never keys your radio.",
                    "AUDITION keys your radio's TUNE carrier at low drive, in short bursts, while the Kiwis measure it. It listens first and won't transmit on a busy frequency. No key-down lasts more than 10 s, the radio rests between bursts, and one Audition transmits for 60 s at most. Click anywhere or press Esc to stop."
                ][txMode.currentIndex]
            }
            Label { text: "Burst"; visible: txMode.currentIndex > 0 }
            RowLayout {
                visible: txMode.currentIndex > 0
                SpinBox {
                    id: burst
                    from: 2
                    to: 10
                    editable: true
                }
                Label { text: "seconds per transmission (10 at most)"; color: "#9a9a9a" }
            }
            Label { text: "Tune drive"; visible: txMode.currentIndex === 2 }
            RowLayout {
                visible: txMode.currentIndex === 2
                SpinBox {
                    id: drive
                    from: 1
                    to: 25
                    editable: true
                }
                Label { text: "% of full power, restored afterwards"; color: "#9a9a9a" }
            }
            Label { text: "Region" }
            ComboBox {
                id: region
                Layout.fillWidth: true
                model: ["United States", "Australia", "World"]
            }
            Label { text: "Area centre" }
            TextField {
                id: areaGrid
                Layout.fillWidth: true
                placeholderText: "A grid square; empty: your own"
                maximumLength: 8
            }
            Label { text: "Within" }
            RowLayout {
                SpinBox {
                    id: radius
                    from: 0
                    to: 12500
                    stepSize: 50
                    editable: true
                }
                Label { text: radius.value === 0 ? "miles (0: anywhere in the region)" : "miles of the area centre"; color: "#9a9a9a" }
            }
            Label { text: "One ear per area" }
            RowLayout {
                SpinBox {
                    id: spread
                    from: 0
                    to: 5000
                    stepSize: 50
                    editable: true
                }
                Label { text: spread.value === 0 ? "miles (0: off, the loudest win)" : "miles at least between Auto radios"; color: "#9a9a9a" }
            }
            Note { text: "Area Audition: to hear yourself near a DX station or across your state, set the area centre to its grid square and a radius. One ear per area keeps the Auto radios apart, so each hears a different place." }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Label {
                visible: !dialog.canSave
                text: "Enter your callsign to start"
                color: "#ff9f0a"
            }
            Item { Layout.fillWidth: true }
            Button {
                text: "Cancel"
                visible: !dialog.firstRun
                onClicked: dialog.close()
            }
            Button {
                text: dialog.firstRun ? "Start" : "Save"
                highlighted: true
                enabled: dialog.canSave && nicerack.engineRunning
                onClicked: dialog.save()
            }
        }
    }

    readonly property bool canSave: {
        const c = callsign.text.trim().toUpperCase()
        return c.length >= 3 && c !== "KA0XYZ"
    }
}
