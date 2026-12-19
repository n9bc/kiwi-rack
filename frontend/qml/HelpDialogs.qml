// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// The Help menu's windows: setting up, how the mouse and keys work, and About Nice Rack.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: help
    anchors.fill: parent

    readonly property string repo: "https://github.com/n9bc/kiwi-rack"
    readonly property string docs: repo + "/blob/main/docs/"

    // Ask Main to open the Settings window or the Audio Check, which live there.
    signal settingsWanted()
    signal audioCheckWanted()

    function showSetup() { setup.open() }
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
    component Heading: Label {
        Layout.fillWidth: true
        Layout.topMargin: 6
        color: "#32c8e6"
        font.pixelSize: 15
        font.bold: true
    }

    // A live checklist: each step turns green as Nice Rack sees it done.
    Dialog {
        id: setup
        title: "Set up Nice Rack"
        modal: true
        anchors.centerIn: parent
        width: Math.min(640, help.width - 40)
        standardButtons: Dialog.Close

        readonly property int receiving: {
            let n = 0
            for (const r of nicerack.radioInfo) if (r && r.dbm && r.dbm.length > 0) ++n
            return n
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 14
            Para { text: "Each step turns green when it's done. The <a href=\"" + help.docs + "walkthrough.md\">walkthrough</a> has every step and every screen, with pictures." }
            SetupStep {
                number: 1
                done: nicerack.engineRunning
                title: "The engine is running"
                detail: done ? "The window has started the engine and is talking to it."
                             : "The window starts the engine by itself. If this stays off, another program may be using port 40110."
            }
            SetupStep {
                number: 2
                done: nicerack.callsignSet
                title: "Your callsign is set"
                detail: "Every KiwiSDR owner sees it in their list of listeners. Nice Rack connects to no Kiwi until it's set. Add your grid square too, for distances."
                action: done ? "Change…" : "Set it…"
                onActed: help.settingsWanted()
            }
            SetupStep {
                number: 3
                done: nicerack.radioConnected
                title: "Your radio is connected"
                detail: done ? "Nice Rack follows " + (nicerack.settings.radioDescription || "your radio") + "."
                             : (nicerack.settings.radioHowTo || "Turn the TCI server on in your SDR program.") + " Pick your kind of radio and its address in Settings."
                action: done ? "" : "Settings…"
                onActed: help.settingsWanted()
            }
            SetupStep {
                number: 4
                done: setup.receiving > 0
                title: "The radios have stations"
                detail: (done ? setup.receiving + " of 6 radios are receiving. " : "")
                        + "Tune your radio to the band you'll use and press AUDITION: it finds the Kiwis that hear your frequency best. Or click the name above a radio to pick one."
                action: nicerack.auditionRunning ? "Audition " + nicerack.auditionDone + "/" + nicerack.auditionTotal : "Run AUDITION"
                onActed: if (!nicerack.auditionRunning && nicerack.engineRunning) nicerack.audition()
            }
            SetupStep {
                number: 5
                done: nicerack.armed
                title: "RECORD is armed"
                detail: "Every Over you transmit is recorded from every radio, and only the Kiwis that really heard you are kept. Turn on Mute on TX in the ⚙ gear so you don't hear yourself while you talk."
                action: done ? "" : "Arm RECORD"
                onActed: if (nicerack.engineRunning) nicerack.toggleArm()
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                Para { text: "Then find out how you sound: the Audio Check walks you through an Over of 15 to 20 seconds and shows which Kiwis heard you. The <a href=\"" + help.docs + "howto.md\">how-to</a> goes on from there." }
                Button {
                    text: "AUDIO CHECK"
                    highlighted: true
                    onClicked: { setup.close(); help.audioCheckWanted() }
                }
            }
        }
    }

    Dialog {
        id: controls
        title: "Mouse and keys"
        modal: true
        anchors.centerIn: parent
        width: Math.min(620, help.width - 40)
        height: Math.min(implicitHeight, help.height - 40)
        standardButtons: Dialog.Close
        ScrollView {
            anchors.fill: parent
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                width: parent.width
                spacing: 8
                Heading { text: "The rack" }
                Para { text: "<b>Click</b> a radio anywhere off its controls to select it. The selected radio, outlined in cyan, is the Solo radio: the one you hear." }
                Para { text: "<b>Double-click</b> a radio to zoom in on it. It fills the window and becomes the Solo radio. <b>Double-click</b> again, or press <b>Esc</b>, to see the whole rack." }
                Para { text: "<b>Click</b> the station name above a radio to choose its station, or set it to Auto. <b>Click</b> the radio name beside it (such as 7760 ▾) to hang a different radio in that slot." }
                Heading { text: "The top bar" }
                Para { text: "<b>RECORD</b> arms recording of every Over. <b>AUDITION</b> finds the Kiwis that hear your frequency best; its <b>▾</b> stops it and sets where it looks. <b>AUDIO CHECK</b> walks you through an Over and shows who heard you, with a play button for each. <b>REPLAY</b> plays the selected radio's last 30 seconds again. <b>RX</b> mutes what you hear. <b>SETTINGS</b> opens Settings; the <b>⚙</b> gear has Settings, Mute on TX and the settings folder." }
                Heading { text: "Knobs and keys on a radio" }
                Para { text: "<b>Drag</b> a knob, or <b>scroll</b> over it, to turn it. <b>Hold</b> a key for its second job." }
                Para { text: "<b>Not every button works yet.</b> Nice Rack is a work in progress: more than half the faceplate keys and knobs work a Kiwi. The rest are lamps that follow your radio, are left to your radio, or aren't built yet, so pressing them does nothing." }
                Para { text: "The big <b>main tuning knob</b> tunes your own radio (TCI, FlexRadio or Hamlib): 10 Hz a step when dragged, 50 Hz a notch of the wheel. All six Kiwis follow. It shows LOCK while you transmit or your radio isn't connected." }
                Para { text: "On the <b>HL2-7851</b>, <b>HL2-990</b> and <b>HL2-9000D</b> the band keys are a number keypad: type kHz (7074) or MHz with a point (14.074), then <b>ENT</b>. <b>CLR</b> / <b>CLEAR</b> clears what you typed." }
                Para { text: "The noise keys (<b>NR</b>, <b>NB</b>, <b>NOTCH</b>, <b>APF</b>), <b>BW</b>, the <b>PBT</b> knobs, <b>AGC</b> and <b>AGC-T</b>, <b>SQL</b>, <b>RIT</b> and <b>Z-BEAT</b> change only what you hear from that radio, never your recordings. Press an AF knob to mute that radio." }
                Para { text: "<b>REPLAY</b> plays its last 30 seconds again. <b>ZOOM</b>, <b>dB SPAN</b>, <b>AVG</b>, <b>PEAK HOLD</b> and <b>SPEED</b> set its scope. <b>ANT</b> chooses its station. <b>MENU</b> or <b>SETTINGS</b> opens Settings. Hold <b>RACK 1-3</b> to store the six stations, tap to recall them." }
                Para { text: "Band and mode keys, <b>ON AIR</b>, <b>TX</b> and <b>TUNE</b> are lamps that follow your radio. Nice Rack never keys it, except for a TUNE Audition you turn on under AUDITION's ▾." }
                Heading { text: "Keyboard" }
                Para { text: "<b>Esc</b> leaves a zoomed radio or closes a window. <b>F1</b> opens the user guide." }
                Para { text: "Every key and knob: <a href=\"" + help.docs + "user-guide.md#the-faceplate-keys-and-knobs\">the user guide</a>. Every screen: <a href=\"" + help.docs + "walkthrough.md#every-screen\">the walkthrough</a>." }
            }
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
            Para { text: "Six public KiwiSDR receivers in one rack, following your own radio (TCI, FlexRadio or Hamlib), with the sound made by WDSP on your computer." }
            Para { text: "Copyright © 2026 Brent, N9BC." }
            Para {
                text: "Free software under the GNU General Public License, version 3 or later. Beta software and a work in progress: not every button works yet. No warranty: use it at your own risk. "
                    + "<a href=\"" + help.repo + "/blob/main/LICENSE\">Licence</a>"
            }
            Para {
                text: "Credits: WDSP by Warren Pratt, NR0V, with the Linux and macOS port by John Melton, G0ORX/N6LYT. Built with Qt 6 and FFTW 3. "
                    + "<a href=\"" + help.repo + "/blob/main/NOTICE.md\">All notices</a>"
            }
            Para { text: "KiwiSDR is a trademark of its owners. Nice Rack is not affiliated with or endorsed by KiwiSDR or any radio maker." }
            Para { text: "What's new: <a href=\"" + help.repo + "/blob/main/CHANGELOG.md\">CHANGELOG</a>. Report a problem: <a href=\"" + help.repo + "/issues\">issues</a>." }
            Para { text: "<a href=\"" + help.repo + "\">" + help.repo + "</a>" }
        }
    }
}
