// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The Help menu's two windows: how the mouse and keys work, and About Nice Rack.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: help
    anchors.fill: parent

    readonly property string repo: "https://github.com/n9bc/kiwi-rack"

    function showControls() { controls.open() }
    function showAbout() { about.open() }

    component Para: Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        textFormat: Text.StyledText
        color: "white"
        font.pixelSize: 14
        linkColor: "#32c8e6"
        onLinkActivated: link => Qt.openUrlExternally(link)
    }

    Dialog {
        id: controls
        title: "Mouse and keys"
        modal: true
        anchors.centerIn: parent
        width: Math.min(560, help.width - 40)
        standardButtons: Dialog.Close
        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Para { text: "<b>Click</b> a radio anywhere off its controls to select it. The selected radio, outlined in cyan, is the one you hear." }
            Para { text: "The <b>RX</b> switch in the top bar mutes and unmutes what you hear. Settings (your callsign, grid square, radio address and Audition area), Mute on TX and the settings file are under the <b>⚙</b> gear, top right. A radio's <b>MENU</b> or <b>SETTINGS</b> key opens Settings too." }
            Para { text: "The noise keys (<b>NR</b>, <b>NB</b>, <b>NOTCH</b>, <b>APF</b>), <b>BW</b>, the <b>PBT</b> knobs, <b>AGC</b> and <b>AGC-T</b>, <b>SQL</b>, <b>RIT</b> and <b>Z-BEAT</b> change only what you hear from that radio, never your recordings. <b>REPLAY</b> plays its last 30 seconds again. <b>ZOOM</b>, <b>dB SPAN</b>, <b>AVG</b>, <b>PEAK HOLD</b> and <b>SPEED</b> set its scope; press an AF knob to mute it. <b>ANT</b> chooses its station. Hold <b>RACK 1-3</b> to store the six stations, tap to recall them." }
            Para { text: "<b>Double-click</b> a radio to zoom in on it. It fills the window and becomes the Solo radio, so its audio keeps playing while the others stay silent." }
            Para { text: "<b>Double-click</b> again, or press <b>Esc</b>, to go back to the whole rack. The radio you zoomed stays the Solo radio." }
            Para { text: "<b>Drag</b> or <b>scroll</b> a knob that works, such as AF volume or RF gain, to turn it." }
            Para { text: "<b>Click</b> the station name above a radio to choose its station, or set it to Auto." }
            Para { text: "<b>F1</b> opens the user guide." }
        }
    }

    Dialog {
        id: about
        title: "About Nice Rack"
        modal: true
        anchors.centerIn: parent
        width: Math.min(560, help.width - 40)
        standardButtons: Dialog.Close
        ColumnLayout {
            anchors.fill: parent
            spacing: 10
            Label {
                text: "Nice Rack " + Qt.application.version
                color: "white"
                font.pixelSize: 22
                font.weight: Font.DemiBold
            }
            Para { text: "Six public KiwiSDR receivers in one rack, following your own radio over TCI, with the sound made by WDSP on your computer." }
            Para { text: "Copyright © 2026 Brent, N9BC." }
            Para {
                text: "Free software under the GNU General Public License, version 3 or later. Beta software and a work in progress, with no warranty: use it at your own risk. "
                    + "<a href=\"" + help.repo + "/blob/main/LICENSE\">Licence</a>"
            }
            Para {
                text: "Credits: WDSP by Warren Pratt, NR0V, with the Linux and macOS port by John Melton, G0ORX/N6LYT. Built with Qt 6 and FFTW 3. "
                    + "<a href=\"" + help.repo + "/blob/main/NOTICE.md\">All notices</a>"
            }
            Para { text: "KiwiSDR is a trademark of its owners. Nice Rack is not affiliated with or endorsed by KiwiSDR or any radio maker." }
            Para { text: "<a href=\"" + help.repo + "\">" + help.repo + "</a>" }
        }
    }
}
