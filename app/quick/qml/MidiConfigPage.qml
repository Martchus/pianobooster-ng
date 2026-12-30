pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

Page {
    id: midiConfigPage
    title: qsTr("MIDI Configuration")

    property list<Action> actions: [
        Action {
            text: qsTr("Refresh")
            icon.name: "view-refresh-symbolic"
            onTriggered: {
                MidiManager.refreshDevices()
                MidiManager.refreshOutputDevices()
            }
        }
    ]
    property list<Action> extraActions: []

    ScrollView {
        id: scrollView
        anchors.fill: parent
        anchors.leftMargin: parent.SafeArea.margins.left + 16
        anchors.rightMargin: parent.SafeArea.margins.right + 16
        anchors.topMargin: 16
        anchors.bottomMargin: parent.SafeArea.margins.bottom + 16
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
            width: scrollView.availableWidth
            spacing: 20

            // MIDI Input Device
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: qsTr("MIDI In:")
                    font.bold: true
                }

                ComboBox {
                    id: midiInCombo
                    Layout.fillWidth: true
                    model: MidiManager.availableDevices
                    currentIndex: MidiManager.currentDevice.length > 0
                                  ? model.indexOf(MidiManager.currentDevice)
                                  : 0
                    onActivated: (index) => MidiManager.connectDeviceByIndex(index)
                }
            }

            // MIDI Output Device
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: qsTr("MIDI Out:")
                    font.bold: true
                }

                ComboBox {
                    id: midiOutCombo
                    Layout.fillWidth: true
                    model: MidiManager.availableOutputDevices
                    currentIndex: MidiManager.currentOutputDevice.length > 0
                                  ? model.indexOf(MidiManager.currentOutputDevice)
                                  : 0
                    onActivated: (index) => MidiManager.connectOutputDeviceByIndex(index)
                }
            }

            // MIDI Output Velocity Gain
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Label {
                    text: qsTr("MIDI Gain: %1%").arg(Math.round(MidiManager.outputVelocityGain * 100))
                    font.bold: true
                }

                Slider {
                    id: midiGainSlider
                    Layout.fillWidth: true
                    from: 0.5
                    to: 2.0
                    stepSize: 0.05
                    value: MidiManager.outputVelocityGain
                    onMoved: MidiManager.outputVelocityGain = value
                }
            }

            // Harpsichord Feedback
            SwitchDelegate {
                Layout.fillWidth: true
                text: qsTr("Harpsichord Feedback")
                checked: MidiManager.harpsichordFeedbackEnabled
                onToggled: MidiManager.harpsichordFeedbackEnabled = checked
            }

            // SoundFont section
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("SoundFont:")
                    font.bold: true
                }

                Label {
                    Layout.fillWidth: true
                    text: Settings.effectiveSoundFontPath.length > 0
                          ? Settings.effectiveSoundFontPath
                          : qsTr("No SoundFont active")
                    font.italic: Settings.effectiveSoundFontPath.length === 0
                    wrapMode: Text.WrapAnywhere
                }

                Label {
                    visible: Settings.hasSoundFontError
                    text: Settings.soundFontError
                    color: Material.color(Material.Red)
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Label {
                    visible: Settings.isDownloadSupported && Settings.storageDirectories.length > 1
                    text: qsTr("Download Location:")
                }

                ComboBox {
                    id: storageDirCombo
                    visible: Settings.isDownloadSupported && Settings.storageDirectories.length > 1
                    Layout.fillWidth: true
                    model: Settings.storageDirectories
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Button {
                        Layout.fillWidth: true
                        text: Settings.isDownloading
                              ? qsTr("Downloading…")
                              : qsTr("Download SoundFont")
                        icon.name: "document-open-symbolic"
                        enabled: Settings.isDownloadSupported && !Settings.isDownloading
                        onClicked: {
                            const dir = Settings.storageDirectories.length > 0
                                ? Settings.storageDirectories[storageDirCombo.currentIndex]
                                : ""
                            Settings.downloadSoundFont(dir)
                        }
                    }

                    Button {
                        Layout.fillWidth: true
                        text: qsTr("Delete SoundFont")
                        icon.name: "edit-clear-symbolic"
                        enabled: Settings.canDeleteInstalledSoundFonts
                        onClicked: Settings.deleteInstalledSoundFonts()
                    }
                }
            }
        }
    }
}
