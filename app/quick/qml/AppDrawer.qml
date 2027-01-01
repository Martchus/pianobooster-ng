pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

Drawer {
    id: appDrawer

    required property StackView pageStack
    required property var openFileDialog
    required property var aboutDialog
    property ScoreView scoreView

    width: Math.min(0.85 * (parent?.width ?? 400), 340)
    height: parent?.height ?? 600

    Component {
        id: midiConfigPageComponent
        MidiConfigPage {}
    }

    CustomFlickable {
        anchors.fill: parent
        contentHeight: drawerLayout.height
        clip: true

        ColumnLayout {
            id: drawerLayout
            width: parent.width
            spacing: 8

            // Header
            Label {
                Layout.fillWidth: true
                text: Qt.application.name
                font.pixelSize: 18
                font.bold: true
                padding: 16
                bottomPadding: 8
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            // File Section
            ItemDelegate {
                Layout.fillWidth: true
                icon.name: "document-open-symbolic"
                text: qsTr("Open File…")
                onClicked: {
                    appDrawer.close()
                    appDrawer.openFileDialog.open()
                }
            }

            ItemDelegate {
                id: recentFilesButton
                Layout.fillWidth: true
                icon.name: "document-open-recent-symbolic"
                text: qsTr("Recent Files")
                enabled: Settings.recentFiles.length > 0
                onClicked: recentFilesMenu.open()

                CustomMenu {
                    id: recentFilesMenu
                    Instantiator {
                        model: Settings.recentFiles
                        delegate: Action {
                            required property string modelData
                            text: modelData.replace(/&/g, "&&")
                            onTriggered: {
                                appDrawer.close()
                                Conductor.openFilePath(modelData)
                            }
                        }
                        onObjectAdded: (index, object) => recentFilesMenu.insertAction(index, object)
                        onObjectRemoved: (index, object) => recentFilesMenu.removeAction(object)
                    }
                    MenuSeparator {
                        visible: Settings.recentFiles.length > 0
                    }
                    Action {
                        text: qsTr("Clear Recent Files")
                        icon.name: "edit-clear-symbolic"
                        enabled: Settings.recentFiles.length > 0
                        onTriggered: {
                            Settings.clearRecentFiles()
                            appDrawer.close()
                        }
                    }
                }
            }

            MenuSeparator {
                Layout.fillWidth: true
            }

            // Practice Controls Section
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                spacing: 12

                Label {
                    text: qsTr("Practice")
                    font.bold: true
                }

                // Mode
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Mode:")
                    }
                    ComboBox {
                        Layout.fillWidth: true
                        model: ["Listen", "Play Along", "Follow You"]
                        currentIndex: Conductor.playMode
                        onActivated: (index) => Conductor.playMode = index
                    }
                }

                // Instrument
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Instrument:")
                        opacity: instrumentCombo.enabled ? 1.0 : 0.5
                    }
                    ComboBox {
                        id: instrumentCombo
                        Layout.fillWidth: true
                        model: Conductor.availableInstruments
                        currentIndex: Conductor.currentInstrumentIndex
                        enabled: Conductor.hasScore && Conductor.availableInstruments.length > 1
                        onActivated: (index) => Conductor.currentInstrumentIndex = index
                    }
                }

                // Hand
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Hand:")
                        opacity: handCombo.enabled ? 1.0 : 0.5
                    }
                    ComboBox {
                        id: handCombo
                        Layout.fillWidth: true
                        model: ["Both", "Right", "Left"]
                        currentIndex: Conductor.practiceHand
                        enabled: Conductor.playMode !== 0 && Conductor.selectedInstrumentStaffCount > 1
                        onActivated: (index) => Conductor.practiceHand = index
                    }
                }

                // Tempo
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Tempo: %1%").arg(Math.round(Conductor.tempoMultiplier * 100))
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 0.2
                        to: 2.0
                        value: Conductor.tempoMultiplier
                        stepSize: 0.05
                        onMoved: Conductor.tempoMultiplier = value
                    }
                }

                // Tolerance
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Tolerance: %1 ms - %2").arg(Conductor.followYouTolerance).arg(Conductor.followYouToleranceDescription)
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 50
                        to: 1000
                        value: Conductor.followYouTolerance
                        stepSize: 25
                        onMoved: Conductor.followYouTolerance = value
                    }
                }
                MenuSeparator {
                    Layout.fillWidth: true
                }

                // Configuration
                SwitchDelegate {
                    Layout.fillWidth: true
                    text: qsTr("Piano Keyboard")
                    checked: Settings.keyboardVisible
                    onToggled: Settings.keyboardVisible = checked
                }
                SwitchDelegate {
                    Layout.fillWidth: true
                    text: qsTr("Accuracy / Rating")
                    checked: Settings.accuracyBoxVisible
                    onToggled: Settings.accuracyBoxVisible = checked
                }
                ItemDelegate {
                    Layout.fillWidth: true
                    icon.name: "preferences-system-symbolic"
                    text: qsTr("MIDI Configuration…")
                    onClicked: {
                        appDrawer.close()
                        appDrawer.pageStack.push(midiConfigPageComponent)
                    }
                }
                MenuSeparator {
                    Layout.fillWidth: true
                }

                // Transpose
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Transpose (Pitch): %1%2").arg(Conductor.transposeOffset > 0 ? "+" : "").arg(Conductor.transposeOffset)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ToolButton {
                            Layout.fillWidth: true
                            icon.name: "list-remove-symbolic"
                            text: qsTr("♭ Down")
                            enabled: Conductor.hasScore && Conductor.transposeOffset > -12
                            onClicked: Conductor.transposeDown()
                        }
                        ToolButton {
                            Layout.fillWidth: true
                            icon.name: "list-add-symbolic"
                            text: qsTr("♯ Up")
                            enabled: Conductor.hasScore && Conductor.transposeOffset < 12
                            onClicked: Conductor.transposeUp()
                        }
                        ToolButton {
                            Layout.fillWidth: true
                            icon.name: "edit-reset-symbolic"
                            text: qsTr("Reset")
                            enabled: Conductor.hasScore && Conductor.transposeOffset !== 0
                            onClicked: Conductor.resetTranspose()
                        }
                    }
                }

                // Key Signature Override
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("Key Signature Override (Notation only):")
                    }
                    ComboBox {
                        id: keySigCombo
                        Layout.fillWidth: true
                        enabled: Conductor.hasScore
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            { text: qsTr("Default (from score)"), value: Conductor.AutoKeySignature },
                            { text: qsTr("C maj / A min (0)"), value: Conductor.C_Major_A_Minor },
                            { text: qsTr("G maj / E min (1 ♯)"), value: Conductor.G_Major_E_Minor },
                            { text: qsTr("D maj / B min (2 ♯)"), value: Conductor.D_Major_B_Minor },
                            { text: qsTr("A maj / F♯ min (3 ♯)"), value: Conductor.A_Major_F_Sharp_Minor },
                            { text: qsTr("E maj / C♯ min (4 ♯)"), value: Conductor.E_Major_C_Sharp_Minor },
                            { text: qsTr("B maj / G♯ min (5 ♯)"), value: Conductor.B_Major_G_Sharp_Minor },
                            { text: qsTr("F♯ maj / D♯ min (6 ♯)"), value: Conductor.F_Sharp_Major_D_Sharp_Minor },
                            { text: qsTr("C♯ maj / A♯ min (7 ♯)"), value: Conductor.C_Sharp_Major_A_Sharp_Minor },
                            { text: qsTr("F maj / D min (1 ♭)"), value: Conductor.F_Major_D_Minor },
                            { text: qsTr("B♭ maj / G min (2 ♭)"), value: Conductor.B_Flat_Major_G_Minor },
                            { text: qsTr("E♭ maj / C min (3 ♭)"), value: Conductor.E_Flat_Major_C_Minor },
                            { text: qsTr("A♭ maj / F min (4 ♭)"), value: Conductor.A_Flat_Major_F_Minor },
                            { text: qsTr("D♭ maj / B♭ min (5 ♭)"), value: Conductor.D_Flat_Major_B_Flat_Minor },
                            { text: qsTr("G♭ maj / E♭ min (6 ♭)"), value: Conductor.G_Flat_Major_E_Flat_Minor },
                            { text: qsTr("C♭ maj / A♭ min (7 ♭)"), value: Conductor.C_Flat_Major_A_Flat_Minor }
                        ]
                        currentIndex: {
                            for (let i = 0; i < model.length; ++i) {
                                if (model[i].value === Conductor.keySignatureOverride) {
                                    return i
                                }
                            }
                            return 0
                        }
                        onActivated: (index) => Conductor.setKeySignatureOverride(model[index].value)
                    }
                }

                // View Mode & Zoom
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        text: qsTr("View & Zoom:")
                    }
                    ToolButton {
                        Layout.fillWidth: true
                        icon.name: Conductor.viewMode === 1 ? "view-media-playlist-symbolic" : "view-continuous-symbolic"
                        text: Conductor.viewMode === 1 ? qsTr("Page View") : qsTr("Single Line View")
                        onClicked: Conductor.viewMode = Conductor.viewMode === 1 ? 0 : 1
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        ToolButton {
                            Layout.fillWidth: true
                            icon.name: "zoom-out-symbolic"
                            text: qsTr("Zoom Out")
                            enabled: Conductor.hasScore
                            onClicked: appDrawer.scoreView?.zoomOut()
                        }
                        ToolButton {
                            Layout.fillWidth: true
                            icon.name: "zoom-in-symbolic"
                            text: qsTr("Zoom In")
                            enabled: Conductor.hasScore
                            onClicked: appDrawer.scoreView?.zoomIn()
                        }
                        ToolButton {
                            Layout.fillWidth: true
                            icon.name: "view-zoom-fit-width-symbolic"
                            text: qsTr("Fit Width")
                            enabled: appDrawer.scoreView?.canZoomToPageWidth ?? false
                            onClicked: appDrawer.scoreView?.zoomToPageWidth()
                        }
                    }
                }
            }
            MenuSeparator {
                Layout.fillWidth: true
            }

            // About
            ItemDelegate {
                Layout.fillWidth: true
                icon.name: "help-about-symbolic"
                text: qsTr("About")
                onClicked: {
                    appDrawer.close()
                    appDrawer.aboutDialog.open()
                }
            }
        }
    }
}
