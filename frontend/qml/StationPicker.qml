// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Brent, N9BC. Part of Nice Rack: https://github.com/n9bc/kiwi-rack
// Chooses the station one radio listens to: pin one by hand, or leave it to Audition.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: picker
    required property int index
    modal: true
    focus: true
    width: 860
    height: 620
    anchors.centerIn: Overlay.overlay
    padding: 20
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle { color: "#1e1e1e"; radius: 10; border.color: "#3a3a3a" }

    readonly property var info: index >= 0 && index < nicerack.radioInfo.length ? nicerack.radioInfo[index] : null
    readonly property bool isAuto: info ? info.auto : false
    readonly property var held: {
        for (const s of nicerack.stations) if (s.heldBy === index) return s
        return null
    }
    readonly property var rows: {
        const q = search.text.toLowerCase()
        if (!q) return nicerack.stations
        return nicerack.stations.filter(s => (s.name + " " + s.location + " " + s.antenna).toLowerCase().includes(q))
    }

    function pin(s) { nicerack.pin(index, s.host, s.port, s.name) }

    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                spacing: 2
                Label { text: "Station for radio " + (picker.index + 1); font.pixelSize: 22; font.bold: true }
                Label { text: "Now: " + (picker.info && picker.info.present ? picker.info.name : "none"); color: "#9a9a9a" }
            }
            Item { Layout.fillWidth: true }
            Switch {
                text: "Auto (Audition picks)"
                checked: picker.isAuto
                // Turning Auto off pins the station it has now, so there has to be one listed.
                enabled: !(picker.isAuto && !picker.held)
                onToggled: {
                    if (checked) nicerack.autoPick(picker.index)
                    else if (picker.held) picker.pin(picker.held)
                    checked = Qt.binding(() => picker.isAuto)
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: search
                Layout.fillWidth: true
                placeholderText: "Search name, place or antenna"
            }
            Button {
                text: nicerack.auditionRunning ? "Audition " + nicerack.auditionDone + "/" + nicerack.auditionTotal : "Run Audition"
                enabled: !nicerack.auditionRunning
                onClicked: nicerack.audition()
            }
        }
        Label {
            visible: nicerack.refusal.length > 0
            text: nicerack.refusal
            color: "#ff9f0a"
            font.bold: true
        }
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            BusyIndicator {
                anchors.centerIn: parent
                visible: !nicerack.stationsLoaded
                running: visible
            }
            Label {
                anchors.centerIn: parent
                visible: nicerack.stationsLoaded && picker.rows.length === 0
                text: search.text ? "No station matches." : "No stations cover this frequency yet."
                color: "#9a9a9a"
            }
            ListView {
                anchors.fill: parent
                clip: true
                visible: nicerack.stationsLoaded
                model: picker.rows
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    readonly property var s: modelData
                    readonly property bool mine: s.heldBy === picker.index
                    width: ListView.view.width
                    height: 50
                    color: index % 2 ? "#232323" : "transparent"
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        spacing: 14
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Label { text: s.name; font.bold: true; elide: Text.ElideRight; Layout.fillWidth: true; textFormat: Text.PlainText }
                            Label {
                                text: [s.location, s.antenna].filter(t => t && t.length).join(" · ")
                                color: "#9a9a9a"; elide: Text.ElideRight; Layout.fillWidth: true; textFormat: Text.PlainText
                            }
                        }
                        Repeater {
                            model: [
                                [s.auditionDb !== undefined ? s.auditionDb.toFixed(1) + " dB" : "–", "audition"],
                                [(s.snrDb ?? 0).toFixed(0) + " dB", "listed SNR"],
                                [s.miles !== undefined ? s.miles.toFixed(0) + " mi" : "–", "distance"],
                                [s.users + "/" + s.usersMax, "users"]
                            ]
                            ColumnLayout {
                                required property var modelData
                                Layout.preferredWidth: 68
                                spacing: 1
                                Label { text: modelData[0]; Layout.alignment: Qt.AlignRight; font.family: "monospace" }
                                Label { text: modelData[1]; Layout.alignment: Qt.AlignRight; font.pixelSize: 10; color: "#9a9a9a" }
                            }
                        }
                        Item {
                            Layout.preferredWidth: 84
                            Layout.fillHeight: true
                            Label {
                                anchors.centerIn: parent
                                visible: mine && !picker.isAuto
                                text: "Pinned"; color: "#32d2ff"
                            }
                            Label {
                                anchors.centerIn: parent
                                visible: s.heldBy !== undefined && s.heldBy !== null && !mine
                                text: "On radio " + (s.heldBy + 1); color: "#9a9a9a"
                            }
                            Label {
                                anchors.centerIn: parent
                                visible: !(mine && !picker.isAuto) && (s.heldBy === undefined || s.heldBy === null || mine) && !s.available
                                text: "Full"; color: "#9a9a9a"
                            }
                            Button {
                                anchors.centerIn: parent
                                visible: !(mine && !picker.isAuto) && (s.heldBy === undefined || s.heldBy === null || mine) && s.available
                                text: "Pin"
                                onClicked: picker.pin(s)
                            }
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: nicerack.directoryStations + " stations in the directory. This list is the 60 best for your frequency."
                color: "#9a9a9a"
            }
            Item { Layout.fillWidth: true }
            Button { text: "Done"; highlighted: true; onClicked: picker.close() }
        }
    }
}
