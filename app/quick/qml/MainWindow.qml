pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs

import Muse.Ui
import QtUtilities
import PianoBooster

ApplicationWindow {
    id: mainWindow
    visible: true
    width: 1200
    height: 800
    title: Conductor.scoreTitle.length > 0
           ? `${Qt.application.name} - ${Conductor.scoreTitle}`
           : Qt.application.name

    readonly property color lightColor: "#ffffff"
    readonly property color darkColor: "#000000"
    Material.theme: Settings.darkModeEnabled ? Material.Dark : Material.Light
    Material.primary: Material.theme === Material.Light ? lightColor : darkColor
    Material.accent: Material.theme === Material.Light ? darkColor : lightColor

    // The notation view relies on IMainWindow::screen() for its GUI scaling.
    // Without this bridge the main window is not associated with the QML window,
    // so guiScaling() falls back to 1 and the score is painted at the wrong scale.
    MainWindowBridge {
        window: mainWindow
    }

    menuBar: MenuBar {
        Material.background: Material.primary
        CustomMenu {
            title: qsTr("&File")
            Action {
                text: qsTr("&Open...")
                icon.name: "document-open-symbolic"
                shortcut: StandardKey.Open
                onTriggered: openFileDialog.open()
            }
            Action {
                text: qsTr("&Reload")
                icon.name: "view-refresh-symbolic"
                enabled: Conductor.hasScore
                onTriggered: Conductor.reloadFile()
            }
            CustomMenu {
                id: recentMenu
                title: qsTr("&Recent")
                icon.name: "document-open-recent-symbolic"
                enabled: Settings.recentFiles.length > 0
                Instantiator {
                    model: Settings.recentFiles
                    delegate: Action {
                        required property string modelData
                        text: modelData.replace(/&/g, "&&")
                        onTriggered: Conductor.openFilePath(modelData)
                    }
                    onObjectAdded: (index, object) => recentMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => recentMenu.removeAction(object)
                }
                MenuSeparator {
                    visible: Settings.recentFiles.length > 0
                }
                Action {
                    text: qsTr("&Clear")
                    icon.name: "edit-clear-symbolic"
                    enabled: Settings.recentFiles.length > 0
                    onTriggered: Settings.clearRecentFiles()
                }
            }
        }
        CustomMenu {
            title: qsTr("&View")
            Action {
                id: toggleKeyboardAction
                text: qsTr("&Keyboard")
                checkable: true
                checked: Settings.keyboardVisible
                onToggled: Settings.keyboardVisible = checked
            }
            Action {
                id: toggleAccuracyBoxAction
                text: qsTr("&Accuracy / Rating")
                checkable: true
                checked: Settings.accuracyBoxVisible
                onToggled: Settings.accuracyBoxVisible = checked
            }
            MenuSeparator {
                visible: Settings.uiSettingsSupported
            }
            Action {
                text: qsTr("&UI settings …")
                icon.name: "preferences-desktop-symbolic"
                enabled: Settings.uiSettingsSupported
                onTriggered: Settings.showUiSettingsDialog()
            }
        }
        CustomMenu {
            title: qsTr("&MIDI")
            CustomMenu {
                id: midiInMenu
                title: qsTr("&Input Device")
                icon.name: "audio-card-symbolic"
                exclusive: true
                Instantiator {
                    model: MidiManager.availableDevices
                    delegate: Action {
                        required property string modelData
                        required property int index
                        property bool autoExclusive: true
                        text: modelData.replace(/&/g, "&&")
                        checkable: true
                        checked: MidiManager.currentDevice === modelData
                        onTriggered: MidiManager.connectDeviceByIndex(index)
                    }
                    onObjectAdded: (index, object) => midiInMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => midiInMenu.removeAction(object)
                }
            }
            CustomMenu {
                id: midiOutMenu
                title: qsTr("&Output Device")
                icon.name: "audio-speakers-symbolic"
                exclusive: true
                Instantiator {
                    model: MidiManager.availableOutputDevices
                    delegate: Action {
                        required property string modelData
                        required property int index
                        property bool autoExclusive: true
                        text: modelData.replace(/&/g, "&&")
                        checkable: true
                        checked: MidiManager.currentOutputDevice === modelData
                        onTriggered: MidiManager.connectOutputDeviceByIndex(index)
                    }
                    onObjectAdded: (index, object) => midiOutMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => midiOutMenu.removeAction(object)
                }
            }
            Action {
                text: qsTr("&Refresh Devices")
                icon.name: "view-refresh-symbolic"
                onTriggered: {
                    MidiManager.refreshDevices()
                    MidiManager.refreshOutputDevices()
                }
            }
            MenuSeparator {}
            Item {
                implicitWidth: Math.max(gainLayout.implicitWidth + 24, 220)
                implicitHeight: gainLayout.implicitHeight + 8
                ColumnLayout {
                    id: gainLayout
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    anchors.topMargin: 4
                    anchors.bottomMargin: 4
                    spacing: 2
                    Label {
                        text: qsTr("MIDI Gain: %1%").arg(Math.round(MidiManager.outputVelocityGain * 100))
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 0.5
                        to: 2.0
                        stepSize: 0.05
                        value: MidiManager.outputVelocityGain
                        onMoved: MidiManager.outputVelocityGain = value
                    }
                }
            }
        }
        CustomMenu {
            title: qsTr("&Transpose")
            Action {
                text: qsTr("Transpose &Up (+1)")
                icon.name: "list-add-symbolic"
                enabled: Conductor.hasScore && Conductor.transposeOffset < 12
                onTriggered: Conductor.transposeUp()
            }
            Action {
                text: qsTr("Transpose &Down (-1)")
                icon.name: "list-remove-symbolic"
                enabled: Conductor.hasScore && Conductor.transposeOffset > -12
                onTriggered: Conductor.transposeDown()
            }
            Action {
                text: qsTr("&Reset Transposition (0)")
                icon.name: "edit-reset-symbolic"
                enabled: Conductor.hasScore && Conductor.transposeOffset !== 0
                onTriggered: Conductor.resetTranspose()
            }
            MenuSeparator {}
            CustomMenu {
                id: setTransposeMenu
                title: qsTr("&Set Transposition")
                icon.name: "music-note-16th-symbolic"
                enabled: Conductor.hasScore
                exclusive: true
                Instantiator {
                    model: [
                        { text: "+12 (Octave Up)", value: 12 },
                        { text: "+11 (Major 7th)", value: 11 },
                        { text: "+10 (Minor 7th)", value: 10 },
                        { text: "+9 (Major 6th)", value: 9 },
                        { text: "+8 (Minor 6th)", value: 8 },
                        { text: "+7 (Perfect 5th)", value: 7 },
                        { text: "+6 (Tritone)", value: 6 },
                        { text: "+5 (Perfect 4th)", value: 5 },
                        { text: "+4 (Major 3rd)", value: 4 },
                        { text: "+3 (Minor 3rd)", value: 3 },
                        { text: "+2 (Major 2nd)", value: 2 },
                        { text: "+1 (Minor 2nd)", value: 1 },
                        { text: "0 (Original Pitch)", value: 0 },
                        { text: "-1 (Minor 2nd)", value: -1 },
                        { text: "-2 (Major 2nd)", value: -2 },
                        { text: "-3 (Minor 3rd)", value: -3 },
                        { text: "-4 (Major 3rd)", value: -4 },
                        { text: "-5 (Perfect 4th)", value: -5 },
                        { text: "-6 (Tritone)", value: -6 },
                        { text: "-7 (Perfect 5th)", value: -7 },
                        { text: "-8 (Minor 6th)", value: -8 },
                        { text: "-9 (Major 6th)", value: -9 },
                        { text: "-10 (Minor 7th)", value: -10 },
                        { text: "-11 (Major 7th)", value: -11 },
                        { text: "-12 (Octave Down)", value: -12 }
                    ]
                    delegate: Action {
                        required property var modelData
                        property bool autoExclusive: true
                        text: modelData.text
                        checkable: true
                        checked: Conductor.transposeOffset === modelData.value
                        onTriggered: Conductor.setTransposeOffset(modelData.value)
                    }
                    onObjectAdded: (index, object) => setTransposeMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => setTransposeMenu.removeAction(object)
                }
            }
        }
        CustomMenu {
            title: qsTr("&Key Signature")
            ActionGroup {
                id: keySigGroup
                exclusive: true
            }
            Action {
                ActionGroup.group: keySigGroup
                text: qsTr("&Default (from score)")
                enabled: Conductor.hasScore
                checkable: true
                checked: Conductor.keySignatureOverride === Conductor.AutoKeySignature
                onTriggered: Conductor.resetKeySignatureOverride()
            }
            MenuSeparator {}
            Action {
                ActionGroup.group: keySigGroup
                text: qsTr("&C Major / A Minor (0 accidentals)")
                enabled: Conductor.hasScore
                checkable: true
                checked: Conductor.keySignatureOverride === Conductor.C_Major_A_Minor
                onTriggered: Conductor.setKeySignatureOverride(Conductor.C_Major_A_Minor)
            }
            CustomMenu {
                id: sharpsMenu
                title: qsTr("&Sharps (♯)")
                enabled: Conductor.hasScore
                exclusive: true
                Instantiator {
                    model: [
                        { text: qsTr("G Major / E Minor (1 ♯)"), value: Conductor.G_Major_E_Minor },
                        { text: qsTr("D Major / B Minor (2 ♯)"), value: Conductor.D_Major_B_Minor },
                        { text: qsTr("A Major / F♯ Minor (3 ♯)"), value: Conductor.A_Major_F_Sharp_Minor },
                        { text: qsTr("E Major / C♯ Minor (4 ♯)"), value: Conductor.E_Major_C_Sharp_Minor },
                        { text: qsTr("B Major / G♯ Minor (5 ♯)"), value: Conductor.B_Major_G_Sharp_Minor },
                        { text: qsTr("F♯ Major / D♯ Minor (6 ♯)"), value: Conductor.F_Sharp_Major_D_Sharp_Minor },
                        { text: qsTr("C♯ Major / A♯ Minor (7 ♯)"), value: Conductor.C_Sharp_Major_A_Sharp_Minor }
                    ]
                    delegate: Action {
                        required property var modelData
                        property bool autoExclusive: true
                        text: modelData.text
                        checkable: true
                        checked: Conductor.keySignatureOverride === modelData.value
                        onTriggered: Conductor.setKeySignatureOverride(modelData.value)
                    }
                    onObjectAdded: (index, object) => sharpsMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => sharpsMenu.removeAction(object)
                }
            }
            CustomMenu {
                id: flatsMenu
                title: qsTr("&Flats (♭)")
                enabled: Conductor.hasScore
                exclusive: true
                Instantiator {
                    model: [
                        { text: qsTr("F Major / D Minor (1 ♭)"), value: Conductor.F_Major_D_Minor },
                        { text: qsTr("B♭ Major / G Minor (2 ♭)"), value: Conductor.B_Flat_Major_G_Minor },
                        { text: qsTr("E♭ Major / C Minor (3 ♭)"), value: Conductor.E_Flat_Major_C_Minor },
                        { text: qsTr("A♭ Major / F Minor (4 ♭)"), value: Conductor.A_Flat_Major_F_Minor },
                        { text: qsTr("D♭ Major / B♭ Minor (5 ♭)"), value: Conductor.D_Flat_Major_B_Flat_Minor },
                        { text: qsTr("G♭ Major / E♭ Minor (6 ♭)"), value: Conductor.G_Flat_Major_E_Flat_Minor },
                        { text: qsTr("C♭ Major / A♭ Minor (7 ♭)"), value: Conductor.C_Flat_Major_A_Flat_Minor }
                    ]
                    delegate: Action {
                        required property var modelData
                        property bool autoExclusive: true
                        text: modelData.text
                        checkable: true
                        checked: Conductor.keySignatureOverride === modelData.value
                        onTriggered: Conductor.setKeySignatureOverride(modelData.value)
                    }
                    onObjectAdded: (index, object) => flatsMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => flatsMenu.removeAction(object)
                }
            }
        }
        CustomMenu {
            title: qsTr("&Options")
            Action {
                id: toggleHarpsichordAction
                text: qsTr("&Harpsichord Feedback")
                checkable: true
                checked: MidiManager.harpsichordFeedbackEnabled
                onTriggered: MidiManager.harpsichordFeedbackEnabled = !MidiManager.harpsichordFeedbackEnabled
            }
            CustomMenu {
                id: soundFontMenu
                title: qsTr("&SoundFont")
                icon.name: "audio-speakers-symbolic"
                ActionGroup {
                    id: soundFontGroup
                    exclusive: true
                }
                Action {
                    ActionGroup.group: soundFontGroup
                    text: qsTr("&Default (Auto-detect)")
                    checkable: true
                    checked: Settings.soundFontPath.length === 0
                    onTriggered: Settings.soundFontPath = ""
                }
                MenuSeparator {
                    visible: Settings.availableSoundFonts.length > 0
                }
                CustomMenu {
                    id: availableSoundFontsMenu
                    title: qsTr("&Discovered SoundFonts")
                    visible: Settings.availableSoundFonts.length > 0
                    Instantiator {
                        model: Settings.availableSoundFonts
                        delegate: Action {
                            required property string modelData
                            ActionGroup.group: soundFontGroup
                            text: {
                                const fileName = modelData.split("/").pop()
                                return `${fileName} (${modelData})`.replace(/&/g, "&&")
                            }
                            checkable: true
                            checked: Settings.soundFontPath === modelData
                            onTriggered: Settings.soundFontPath = modelData
                        }
                        onObjectAdded: (index, object) => availableSoundFontsMenu.insertAction(index, object)
                        onObjectRemoved: (index, object) => availableSoundFontsMenu.removeAction(object)
                    }
                }
                MenuSeparator {}
                Action {
                    text: qsTr("&Choose Custom SoundFont…")
                    icon.name: "document-open-symbolic"
                    onTriggered: soundFontFileDialog.open()
                }
                Action {
                    text: qsTr("&Refresh SoundFonts")
                    icon.name: "view-refresh-symbolic"
                    onTriggered: Settings.refreshSoundFonts()
                }
                Action {
                    text: qsTr("Delete &Installed SoundFonts")
                    icon.name: "edit-clear-symbolic"
                    enabled: Settings.canDeleteInstalledSoundFonts
                    onTriggered: Settings.deleteInstalledSoundFonts()
                }
            }
            MenuSeparator {}
            Item {
                implicitWidth: Math.max(toleranceLayout.implicitWidth + 24, 220)
                implicitHeight: toleranceLayout.implicitHeight + 8
                ColumnLayout {
                    id: toleranceLayout
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    anchors.topMargin: 4
                    anchors.bottomMargin: 4
                    spacing: 2
                    Label {
                        text: qsTr("Tolerance: %1 ms - %2").arg(Conductor.followYouTolerance).arg(Conductor.followYouToleranceDescription)
                    }
                    Slider {
                        Layout.fillWidth: true
                        from: 50
                        to: 1000
                        stepSize: 25
                        value: Conductor.followYouTolerance
                        onMoved: Conductor.followYouTolerance = value
                    }
                }
            }
        }
        CustomMenu {
            title: qsTr("?")
            Action {
                text: qsTr("&About")
                icon.name: "help-about-symbolic"
                onTriggered: aboutDialog.open()
            }
        }
    }

    FileDialog {
        id: openFileDialog
        title: qsTr("Select Score or MIDI file")
        nameFilters: [
            qsTr("Music files (*.mid *.midi *.mscz *.mscx *.musicxml *.mxl)"),
            qsTr("MIDI files (*.mid *.midi)"),
            qsTr("MuseScore files (*.mscz *.mscx)"),
            qsTr("MusicXML files (*.musicxml *.mxl)"),
            qsTr("All files (*)")
        ]
        onAccepted: Conductor.openFile(openFileDialog.selectedFile)
    }

    FileDialog {
        id: soundFontFileDialog
        title: qsTr("Select SoundFont file")
        nameFilters: [
            qsTr("SoundFont files (*.sf2 *.sf3)"),
            qsTr("SoundFont 2 files (*.sf2)"),
            qsTr("SoundFont 3 files (*.sf3)"),
            qsTr("All files (*)")
        ]
        onAccepted: Settings.setSoundFontFromFile(soundFontFileDialog.selectedFile)
    }

    AboutDialog {
        id: aboutDialog
        popupType: Popup.Window
    }

    SettingsErrorDialog {}

    header: ToolBar {
        Material.background: Material.primary
        leftPadding: 5
        rightPadding: 5
        contentItem: HeaderToolBarContent {
            scoreView: mainScoreView
            onOpenFileRequested: openFileDialog.open()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ScoreView {
            id: mainScoreView
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        PianoKeyboard {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            visible: toggleKeyboardAction.checked
        }
    }
}
