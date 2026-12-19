// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Nice Rack's window: rack-wide controls over six radios, each live on its own Kiwi.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick3D

ApplicationWindow {
    id: win
    width: 1600
    height: 1000
    minimumWidth: 900
    minimumHeight: 560
    visible: true
    title: "Nice Rack"
    color: "black"
    palette.window: "#171717"
    palette.windowText: "white"
    palette.base: "#101010"
    palette.text: "white"
    palette.button: "#2a2a2a"
    palette.buttonText: "white"
    palette.highlight: "#00aac8"
    palette.placeholderText: "#8c8c8c"

    readonly property string docs: "https://github.com/n9bc/kiwi-rack/blob/main/docs/"
    // How much the top bar has to squeeze: 0 roomy, 1 shorter labels, 2 smallest (SETTINGS is
    // then only in the gear).
    readonly property int barTier: width >= 1480 ? 0 : width >= 1200 ? 1 : 2

    menuBar: MenuBar {
        Menu {
            title: "&Help"
            Action {
                text: "Set up Nice Rack"
                onTriggered: helpDialogs.showSetup()
            }
            Action {
                text: "Audio Check: how do I sound?"
                enabled: nicerack.engineRunning
                onTriggered: audioCheck.open()
            }
            Action {
                text: "Every screen"
                onTriggered: Qt.openUrlExternally(win.docs + "walkthrough.md#every-screen")
            }
            MenuSeparator {}
            Action {
                text: "User guide"
                shortcut: StandardKey.HelpContents
                onTriggered: Qt.openUrlExternally(win.docs + "user-guide.md")
            }
            Action {
                text: "How-to"
                onTriggered: Qt.openUrlExternally(win.docs + "howto.md")
            }
            Action {
                text: "Mouse and keys"
                onTriggered: helpDialogs.showControls()
            }
            MenuSeparator {}
            Action {
                text: "Report a problem"
                onTriggered: Qt.openUrlExternally("https://github.com/n9bc/kiwi-rack/issues")
            }
            MenuSeparator {}
            Action {
                text: "About Nice Rack"
                onTriggered: helpDialogs.showAbout()
            }
        }
    }

    // Choosing TUNE the first time asks for a confirmation (ADR 0014).
    function setAuditionTx(mode) {
        if (mode === "tune" && !nicerack.settings.tuneConfirmed) tuneConfirm.ask({})
        else nicerack.saveSettings({ "auditionTx": mode })
    }

    // Esc stops a transmitting Audition, before anything else.
    Shortcut {
        sequence: StandardKey.Cancel
        enabled: nicerack.auditionRunning && (nicerack.auditionTx.mode || "listen") !== "listen"
        onActivated: nicerack.stopAudition()
    }

    // Esc leaves a zoomed radio (the station picker takes Esc for itself while it's open).
    Shortcut {
        sequence: StandardKey.Cancel
        enabled: nicerack.zoomed >= 0 && nicerack.picking < 0 &&
                 !(nicerack.auditionRunning && (nicerack.auditionTx.mode || "listen") !== "listen")
        onActivated: nicerack.unzoom()
    }

    header: Rectangle {
        height: 64
        color: "#171717"
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: win.barTier < 2 ? 18 : 10
            anchors.rightMargin: win.barTier < 2 ? 18 : 10
            spacing: win.barTier === 0 ? 16 : 10

            RecordButton {
                armed: nicerack.armed
                recording: nicerack.recording
                enabled: nicerack.engineRunning
                onClicked: nicerack.toggleArm()
            }
            AbstractButton {
                id: audition
                // How AUDITION gets its signal, on the key itself so nobody misses it (ADR 0014).
                readonly property string txMode: nicerack.auditionTx.mode || "listen"
                readonly property color tint: txMode === "tune" ? "#ff453a" : txMode === "manual" ? "#ff9f0a" : "#32c8e6"
                enabled: nicerack.engineRunning && !nicerack.auditionRunning
                hoverEnabled: true
                ToolTip.visible: hovered
                ToolTip.text: txMode === "tune"
                              ? "TUNE Audition: Nice Rack keys your radio's TUNE carrier at low drive, in short bursts, while up to 50 Kiwis measure it. Change it in the ▾ menu."
                              : txMode === "manual"
                                ? "Manual TX Audition: Nice Rack tells you when to key and talk, and measures you on up to 50 Kiwis. It never keys your radio. Change it in the ▾ menu."
                                : "Listen only: compares up to 50 Kiwis on whatever is already on your frequency. Never transmits. Radios set to Auto get the best ones; pinned radios stay as they are."
                implicitHeight: 44
                implicitWidth: auditionRow.implicitWidth + (win.barTier === 2 ? 18 : 28)
                background: Rectangle {
                    radius: 8
                    color: Qt.rgba(audition.tint.r, audition.tint.g, audition.tint.b, nicerack.auditionRunning ? 0.15 : 0.25)
                    border.color: audition.tint
                    border.width: audition.txMode === "listen" ? 1.5 : 2.5
                    opacity: nicerack.engineRunning ? 1 : 0.5
                }
                contentItem: Row {
                    id: auditionRow
                    spacing: 8
                    leftPadding: 14
                    ProgressBar {
                        visible: nicerack.auditionRunning
                        width: 60
                        anchors.verticalCenter: parent.verticalCenter
                        from: 0
                        to: Math.max(nicerack.auditionTotal, 1)
                        value: nicerack.auditionDone
                    }
                    Column {
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 0
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: nicerack.auditionRunning ? "Audition " + nicerack.auditionDone + "/" + nicerack.auditionTotal : "AUDITION"
                            color: "white"
                            font.pixelSize: win.barTier === 2 ? 13 : 15
                            font.bold: true
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: audition.txMode === "tune" ? "TX: TUNE" : audition.txMode === "manual" ? "TX: MANUAL" : "LISTEN ONLY"
                            color: audition.txMode === "listen" ? "#9a9a9a" : audition.tint
                            font.pixelSize: 10
                            font.bold: audition.txMode !== "listen"
                            font.letterSpacing: 0.5
                        }
                    }
                }
                onClicked: nicerack.audition()
            }
            // Where Audition looks.
            ToolButton {
                id: auditionMenuButton
                text: "▾"
                font.pixelSize: 16
                implicitWidth: 28
                implicitHeight: 38
                Layout.leftMargin: -18
                hoverEnabled: true
                ToolTip.visible: hovered && !auditionMenu.visible
                ToolTip.text: "Transmit or listen only, and where Audition looks: region, area, one ear per area"
                onClicked: auditionMenu.popup(auditionMenuButton, 0, auditionMenuButton.height)
                Menu {
                    id: auditionMenu
                    // Wide enough for "TUNE: Nice Rack keys my radio" in full.
                    width: 280
                    MenuItem {
                        text: "Stop Audition"
                        enabled: nicerack.auditionRunning
                        onTriggered: nicerack.stopAudition()
                    }
                    MenuSeparator {}
                    // Transmit or not: near the top of the menu, so it is never a surprise.
                    MenuItem {
                        text: "Listen only (never transmits)"
                        checkable: true
                        checked: audition.txMode === "listen"
                        enabled: nicerack.engineRunning && !nicerack.auditionRunning
                        onTriggered: {
                            win.setAuditionTx("listen")
                            checked = Qt.binding(() => audition.txMode === "listen")
                        }
                    }
                    MenuItem {
                        text: "Manual TX: I key and talk"
                        checkable: true
                        checked: audition.txMode === "manual"
                        enabled: nicerack.engineRunning && !nicerack.auditionRunning
                        onTriggered: {
                            win.setAuditionTx("manual")
                            checked = Qt.binding(() => audition.txMode === "manual")
                        }
                    }
                    MenuItem {
                        text: "TUNE: Nice Rack keys my radio"
                        checkable: true
                        checked: audition.txMode === "tune"
                        enabled: nicerack.engineRunning && !nicerack.auditionRunning
                        onTriggered: {
                            win.setAuditionTx("tune")
                            checked = Qt.binding(() => audition.txMode === "tune")
                        }
                    }
                    MenuSeparator {}
                    Instantiator {
                        model: [["us", "United States"], ["au", "Australia"], ["world", "World"]]
                        onObjectAdded: (i, item) => auditionMenu.insertItem(6 + i, item)   // after Stop, the three modes and two separators
                        onObjectRemoved: (i, item) => auditionMenu.removeItem(item)
                        delegate: MenuItem {
                            required property var modelData
                            text: modelData[1]
                            checkable: true
                            checked: nicerack.auditionRegion === modelData[0]
                            enabled: nicerack.engineRunning
                            onTriggered: {
                                nicerack.setAuditionRegion(modelData[0])
                                checked = Qt.binding(() => nicerack.auditionRegion === modelData[0])
                            }
                        }
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Area and one ear per area…"
                        onTriggered: settingsDialog.open()
                    }
                }
            }
            TopButton {
                text: "AUDIO CHECK"
                compact: win.barTier === 2
                tint: "#30d158"
                enabled: nicerack.engineRunning
                lit: audioCheck.visible
                tip: "How do I sound? A step-by-step check: get ready, talk for 15 to 20 seconds, then see which Kiwis heard you and listen to yourself."
                onClicked: audioCheck.visible ? audioCheck.close() : audioCheck.open()
            }
            TopButton {
                text: nicerack.replaying >= 0 || nicerack.playingFile.length > 0 ? "■ STOP" : "REPLAY"
                tint: "#ff9f0a"
                compact: win.barTier === 2
                enabled: nicerack.engineRunning
                lit: nicerack.replaying >= 0 || nicerack.playingFile.length > 0
                tip: lit ? "Stop and go back to the live audio" : "Play the selected radio's last 30 seconds again (its REPLAY key does the same)"
                onClicked: nicerack.toggleReplay()
            }
            Switch {
                text: "RX"
                checked: !nicerack.rxMuted
                onToggled: {
                    nicerack.rxMuted = !checked
                    checked = Qt.binding(() => !nicerack.rxMuted)
                }
                hoverEnabled: true
                ToolTip.visible: hovered
                ToolTip.text: checked ? "You hear the selected radio. Switch off to mute." : "Muted. Switch on to hear the selected radio."
            }
            Item { Layout.fillWidth: true }
            Column {
                visible: nicerack.vfoText.length > 0
                spacing: 1
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: nicerack.vfoText
                    color: "white"
                    font.pixelSize: win.barTier === 0 ? 26 : 20
                    font.weight: Font.DemiBold
                    font.family: "monospace"
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: nicerack.modeText
                    color: nicerack.modeSupported ? "#9a9a9a" : "#ff9f0a"
                    font.pixelSize: 12
                    font.weight: Font.Medium
                }
            }
            Item { Layout.fillWidth: true }
            Button {
                visible: nicerack.lastOverHeard >= 0
                text: (win.barTier === 0 ? "Last Over: " : "") + nicerack.lastOverHeard + " heard"
                onClicked: nicerack.openLastOver()
                hoverEnabled: true
                ToolTip.visible: hovered
                ToolTip.text: "Open this Over's recordings"
            }
            Column {
                spacing: 4
                Lamp { on: nicerack.radioConnected; text: on ? "Radio connected" : "Radio disconnected"; shortText: "Radio"; compact: win.barTier > 0 }
                Lamp { on: nicerack.engineRunning; text: on ? "Engine running" : "Engine not running"; shortText: "Engine"; compact: win.barTier > 0 }
            }
            TopButton {
                text: "SETTINGS"
                visible: win.barTier < 2
                tint: "#9a9a9a"
                enabled: nicerack.engineRunning
                tip: "Your callsign, grid square, radio link, Hearing test and where Audition looks"
                onClicked: settingsDialog.open()
                Layout.rightMargin: -10
            }
            ToolButton {
                id: gear
                text: "⚙"
                font.pixelSize: 26
                implicitWidth: 44
                implicitHeight: 44
                hoverEnabled: true
                ToolTip.visible: hovered && !settingsMenu.visible
                ToolTip.text: "Settings"
                onClicked: settingsMenu.popup(gear, gear.width - settingsMenu.width, gear.height)
                Menu {
                    id: settingsMenu
                    MenuItem {
                        text: "Settings…"
                        enabled: nicerack.engineRunning
                        onTriggered: settingsDialog.open()
                    }
                    MenuItem {
                        text: "Audio Check…"
                        enabled: nicerack.engineRunning
                        onTriggered: audioCheck.open()
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Mute on TX"
                        checkable: true
                        enabled: nicerack.engineRunning
                        checked: nicerack.muteOnTx
                        onTriggered: {
                            nicerack.setMuteOnTx(checked)
                            checked = Qt.binding(() => nicerack.muteOnTx)
                        }
                    }
                    MenuSeparator {}
                    MenuItem {
                        text: "Open settings folder (rack.json)"
                        onTriggered: Qt.openUrlExternally(settingsFolder)
                    }
                    MenuItem {
                        text: "Mouse and keys"
                        onTriggered: helpDialogs.showControls()
                    }
                    MenuItem {
                        text: "About Nice Rack"
                        onTriggered: helpDialogs.showAbout()
                    }
                }
            }
        }
    }

    Item {
        id: rackArea
        anchors.fill: parent
        onWidthChanged: nicerack.fit(width, height)
        onHeightChanged: nicerack.fit(width, height)
        Component.onCompleted: nicerack.fit(width, height)

        View3D {
            id: view
            anchors.fill: parent
            environment: SceneEnvironment {
                backgroundMode: SceneEnvironment.Color
                clearColor: "black"
                antialiasingMode: SceneEnvironment.MSAA
                antialiasingQuality: SceneEnvironment.High
                lightProbe: Texture { textureData: studio }
                probeExposure: 0.8
            }

            PerspectiveCamera {
                fieldOfView: nicerack.fov
                clipNear: 10
                clipFar: nicerack.cameraDistance * 2 + 1000
                position: Qt.vector3d(0, 0, nicerack.cameraDistance)
            }

            // Key light high and left, rim light behind, fill from the right: the Mac's rig.
            DirectionalLight {
                brightness: 1.4
                eulerRotation: Qt.vector3d(-53, -22, 0)
                castsShadow: true
                shadowMapQuality: Light.ShadowMapQualityHigh
                shadowMapFar: nicerack.cameraDistance * 2 + 1000
                shadowFactor: 35
            }
            DirectionalLight {
                brightness: 0.6
                eulerRotation: Qt.vector3d(-45, 172, 0)
            }
            PointLight {
                position: Qt.vector3d(450, 350, nicerack.cameraDistance * 0.4)
                brightness: 0.9
                quadraticFade: 0
                linearFade: 0
            }

            FaceNode { face: nicerack.frame }

            Repeater3D {
                model: nicerack.radios
                delegate: Node {
                    required property QtObject modelData
                    required property int index
                    readonly property var place: nicerack.placements[index]
                    position: Qt.vector3d(place.x, place.y, 0)
                    scale: Qt.vector3d(place.scale, place.scale, place.scale)
                    FaceNode { face: modelData.face }
                }
            }
        }

        // The Solo radio's bright edge, and the state of any that isn't receiving.
        Repeater {
            model: nicerack.radios.length
            delegate: Item {
                required property int index
                readonly property rect r: { nicerack.placements; return nicerack.radioRect(index) }
                readonly property var info: nicerack.radioInfo[index]
                visible: r.width > 0
                x: r.x
                y: r.y
                width: r.width
                height: r.height
                Rectangle {
                    anchors.fill: parent
                    radius: 6
                    color: "transparent"
                    border.width: 3
                    border.color: "#32d2ff"
                    visible: info && info.solo
                }
                Rectangle {
                    anchors.centerIn: parent
                    visible: info && info.note.length > 0
                    width: noteText.implicitWidth + 28
                    height: noteText.implicitHeight + 16
                    radius: height / 2
                    color: Qt.rgba(0, 0, 0, 0.85)
                    border.color: Qt.rgba(1, 0.62, 0.04, 0.8)
                    Text {
                        id: noteText
                        anchors.centerIn: parent
                        text: info ? info.note : ""
                        color: "white"
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                    }
                }
            }
        }

        // One gesture for every press: the rack finds the radio and the control under it.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            preventStealing: true
            onPressed: mouse => nicerack.pointerPressed(mouse.x, mouse.y)
            onPositionChanged: mouse => nicerack.pointerMoved(mouse.x, mouse.y)
            onReleased: mouse => nicerack.pointerReleased(mouse.x, mouse.y)
            onCanceled: nicerack.pointerCancelled()
            onWheel: wheel => nicerack.wheel(wheel.x, wheel.y, wheel.angleDelta.y)
        }

        // The strip over each radio: its station (a click picks another), signal and volume.
        Repeater {
            model: nicerack.radios.length
            delegate: Item {
                id: strip
                required property int index
                readonly property rect r: { nicerack.placements; return nicerack.radioRect(index) }
                readonly property var info: nicerack.radioInfo[index]
                readonly property real h: nicerack.stripHeight
                readonly property real fontPx: Math.min(Math.max(h * 0.6, 9), 16)
                visible: r.width > 0
                x: r.x
                y: r.y - h
                width: r.width
                height: h
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    spacing: 8
                    AbstractButton {
                        enabled: strip.info && strip.info.present
                        Layout.fillHeight: true
                        implicitWidth: stationRow.implicitWidth
                        hoverEnabled: true
                        ToolTip.visible: hovered
                        ToolTip.text: "Choose the station for this radio"
                        onClicked: nicerack.picking = strip.index
                        contentItem: Row {
                            id: stationRow
                            spacing: 6
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: strip.info ? strip.info.name : ""
                                color: strip.info && strip.info.solo ? "#32d2ff" : "white"
                                font.pixelSize: strip.fontPx
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: pill.implicitWidth + 10
                                height: pill.implicitHeight + 2
                                radius: height / 2
                                color: strip.info && strip.info.auto ? Qt.rgba(0.2, 0.82, 1, 0.35) : Qt.rgba(0.6, 0.6, 0.6, 0.35)
                                Text {
                                    id: pill
                                    anchors.centerIn: parent
                                    text: strip.info && strip.info.auto ? "AUTO" : "PINNED"
                                    color: "white"
                                    font.pixelSize: Math.min(Math.max(strip.h * 0.42, 8), 11)
                                    font.bold: true
                                }
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "▾"
                                color: "#9a9a9a"
                                font.pixelSize: Math.min(Math.max(strip.h * 0.55, 8), 13)
                            }
                        }
                    }
                    // Which radio hangs in this slot. Any radio can go in any slot, and in more than one.
                    AbstractButton {
                        id: faceButton
                        Layout.fillHeight: true
                        implicitWidth: faceRow.implicitWidth + 12
                        hoverEnabled: true
                        ToolTip.visible: hovered && !faceMenu.visible
                        ToolTip.text: "Choose which radio is in this slot"
                        onClicked: faceMenu.popup(faceButton, 0, faceButton.height)
                        background: Rectangle {
                            radius: 4
                            color: faceButton.hovered || faceMenu.visible ? Qt.rgba(1, 1, 1, 0.12) : "transparent"
                            border.color: Qt.rgba(1, 1, 1, 0.25)
                        }
                        contentItem: Row {
                            id: faceRow
                            spacing: 4
                            leftPadding: 6
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: strip.info ? strip.info.faceTitle : ""
                                color: "white"
                                font.pixelSize: strip.fontPx
                            }
                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "▾"
                                color: "#9a9a9a"
                                font.pixelSize: Math.min(Math.max(strip.h * 0.55, 8), 13)
                            }
                        }
                        Menu {
                            id: faceMenu
                            Instantiator {
                                model: nicerack.faceChoices
                                delegate: MenuItem {
                                    required property var modelData
                                    text: modelData.title
                                    checkable: true
                                    checked: !!strip.info && strip.info.face === modelData.id
                                    onTriggered: {
                                        nicerack.setFace(strip.index, modelData.id)
                                        checked = Qt.binding(() => !!strip.info && strip.info.face === modelData.id)
                                    }
                                }
                                onObjectAdded: (i, item) => faceMenu.insertItem(i, item)
                                onObjectRemoved: (i, item) => faceMenu.removeItem(item)
                            }
                        }
                    }
                    Text {
                        visible: strip.info && strip.info.solo
                        text: strip.info && strip.info.muted ? "SOLO, MUTED" : "SOLO"
                        color: strip.info && strip.info.muted ? "#ff9f0a" : "#32d2ff"
                        font.pixelSize: strip.fontPx
                        font.bold: true
                    }
                    Text {
                        visible: strip.info && strip.info.overloaded
                        text: "OVL"
                        color: "#ff3b30"
                        font.pixelSize: strip.fontPx
                        font.bold: true
                    }
                    Text {
                        visible: text.length > 0
                        text: strip.info ? strip.info.timeLeft : ""
                        color: strip.info && strip.info.timeShort ? "#ff9f0a" : "#9a9a9a"
                        font.pixelSize: strip.fontPx
                    }
                    Text {
                        visible: strip.info && strip.info.recording
                        text: "REC"
                        color: "#ff3b30"
                        font.pixelSize: strip.fontPx
                        font.bold: true
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        visible: text.length > 0
                        text: strip.info ? strip.info.dbm : ""
                        color: "white"
                        font.pixelSize: strip.fontPx
                    }
                    Text {
                        text: strip.info ? strip.info.volume : ""
                        color: "#9a9a9a"
                        font.pixelSize: strip.fontPx
                    }
                }
            }
        }

        // How to leave a zoomed radio.
        Rectangle {
            visible: nicerack.zoomed >= 0
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 12
            width: zoomText.implicitWidth + 32
            height: zoomText.implicitHeight + 14
            radius: height / 2
            color: Qt.rgba(0, 0, 0, 0.75)
            border.color: "#32d2ff"
            Text {
                id: zoomText
                anchors.centerIn: parent
                text: "Double-click the radio or press Esc to see the whole rack"
                color: "white"
                font.pixelSize: 13
            }
        }

        // Why the engine refused the last command, for a few seconds.
        Rectangle {
            visible: nicerack.refusal.length > 0 && nicerack.picking < 0
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.top: parent.top
            anchors.topMargin: 10
            width: refusalText.implicitWidth + 32
            height: refusalText.implicitHeight + 18
            radius: height / 2
            color: "#ff9f0a"
            Text {
                id: refusalText
                anchors.centerIn: parent
                text: nicerack.refusal
                color: "black"
                font.pixelSize: 14
                font.weight: Font.DemiBold
            }
        }
    }

    // A TUNE Audition transmitted: identify.
    Rectangle {
        visible: nicerack.idReminder && !txOverlay.active
        parent: Overlay.overlay
        z: 900
        anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
        y: 80
        width: idRow.implicitWidth + 36
        height: idRow.implicitHeight + 20
        radius: 10
        color: "#ff9f0a"
        RowLayout {
            id: idRow
            anchors.centerIn: parent
            spacing: 16
            Text {
                text: "TUNE Audition transmitted. Give your callsign now."
                color: "black"
                font.pixelSize: 15
                font.bold: true
            }
            Button {
                text: "Done"
                onClicked: nicerack.dismissIdReminder()
            }
        }
    }

    TxAuditionOverlay {
        id: txOverlay
        parent: Overlay.overlay
        anchors.fill: parent
        z: 1000
    }

    TuneConfirmDialog {
        id: tuneConfirm
        onConfirmed: values => nicerack.saveSettings(values)
    }

    HelpDialogs {
        id: helpDialogs
        onSettingsWanted: settingsDialog.open()
        onAudioCheckWanted: audioCheck.open()
    }

    AudioCheck {
        id: audioCheck
        onSettingsWanted: settingsDialog.open()
    }

    SettingsDialog { id: settingsDialog }

    // MENU and SETTINGS keys on the faces; and a first run, until a callsign is set.
    property bool askedForCallsign: false
    Connections {
        target: nicerack
        function onSettingsRequested() { settingsDialog.open() }
        function onStateChanged() {
            if (nicerack.engineRunning && !nicerack.callsignSet && !win.askedForCallsign) {
                win.askedForCallsign = true
                settingsDialog.open()
            }
        }
    }

    Loader {
        active: nicerack.picking >= 0
        sourceComponent: StationPicker {
            index: nicerack.picking
            visible: true
            onClosed: nicerack.picking = -1
        }
    }
}
