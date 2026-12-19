// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Asked once, the first time TUNE Audition is chosen: it is the only thing in Nice Rack that
// keys the radio, so the user agrees to it knowing exactly what it does (ADR 0014).
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: dialog
    modal: true
    focus: true
    width: 560
    anchors.centerIn: Overlay.overlay
    padding: 22
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { color: "#1e1e1e"; radius: 10; border.color: "#ff453a"; border.width: 2 }

    // Settings to save with the confirmation, or {} to switch the mode alone.
    property var pending: ({})
    signal confirmed(var values)

    function ask(values) {
        pending = values || {}
        open()
    }

    readonly property var s: nicerack.settings

    contentItem: ColumnLayout {
        spacing: 12
        Label {
            text: "⚠  TUNE Audition transmits"
            font.pixelSize: 22
            font.bold: true
            color: "#ff6b60"
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 14
            color: "white"
            text: "With TUNE chosen, pressing AUDITION makes Nice Rack <b>key your radio</b>. It turns on your SDR program's TUNE carrier over TCI, so the Kiwis can measure your own signal."
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: "#d0d0d0"
            textFormat: Text.RichText
            text: "<ul style='margin-left:-20px'>" +
                  "<li>Low tune drive: <b>" + (dialog.pending.tuneDrivePercent || dialog.s.tuneDrivePercent || 10) + "%</b>, restored afterwards.</li>" +
                  "<li>Bursts of <b>" + (dialog.pending.auditionBurstSeconds || dialog.s.auditionBurstSeconds || 5) + " s</b>. No key-down ever lasts more than 10 s.</li>" +
                  "<li>The radio rests at least as long as each burst before the next one.</li>" +
                  "<li>At most <b>60 s</b> of transmitting in one Audition.</li>" +
                  "<li>It listens first and does not transmit if the frequency is busy.</li>" +
                  "<li>Click anywhere, press Esc, key your radio, or lose the radio's connection, and the carrier stops at once.</li>" +
                  "</ul>"
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: "#ff9f0a"
            text: "Before you use it, make sure your antenna, tuner and any amplifier are ready for a carrier, and that you may transmit on the frequency. Give your callsign afterwards."
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 6
            Item { Layout.fillWidth: true }
            Button {
                text: "Cancel"
                onClicked: dialog.close()
            }
            Button {
                text: "Yes, let Nice Rack transmit"
                highlighted: true
                onClicked: {
                    const v = Object.assign({}, dialog.pending)
                    v.auditionTx = "tune"
                    v.confirmTune = true
                    dialog.close()
                    dialog.confirmed(v)
                }
            }
        }
    }
}
