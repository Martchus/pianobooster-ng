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
            MenuSeparator {
                visible: Settings.uiSettingsSupported
            }
            Action {
                text: qsTr("&UI settings …")
                enabled: Settings.uiSettingsSupported
                onTriggered: Settings.showUiSettingsDialog()
            }
        }
        CustomMenu {
            title: qsTr("&MIDI")
            CustomMenu {
                id: midiInMenu
                title: qsTr("&Input Device")
                Instantiator {
                    model: MidiManager.availableDevices
                    delegate: Action {
                        required property string modelData
                        required property int index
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
                Instantiator {
                    model: MidiManager.availableOutputDevices
                    delegate: Action {
                        required property string modelData
                        required property int index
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
            title: qsTr("&Options")
            Action {
                id: toggleHarpsichordAction
                text: qsTr("&Harpsichord Feedback")
                checkable: true
                checked: MidiManager.harpsichordFeedbackEnabled
                onTriggered: MidiManager.harpsichordFeedbackEnabled = !MidiManager.harpsichordFeedbackEnabled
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

    AboutDialog {
        id: aboutDialog
        popupType: Popup.Window
    }

    SettingsErrorDialog {}

    header: ToolBar {
        Material.background: Material.primary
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
