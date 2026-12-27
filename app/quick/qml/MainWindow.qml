pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Muse.Ui
import PianoBooster

ApplicationWindow {
    id: mainWindow
    visible: true
    width: 1200
    height: 800
    title: Conductor.scoreTitle.length > 0
           ? `${Qt.application.name} - ${Conductor.scoreTitle}`
           : Qt.application.name

    // The notation view relies on IMainWindow::screen() for its GUI scaling.
    // Without this bridge the main window is not associated with the QML window,
    // so guiScaling() falls back to 1 and the score is painted at the wrong scale.
    MainWindowBridge {
        window: mainWindow
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("&File")
            Action {
                text: qsTr("&Open...")
                icon.name: "document-open-symbolic"
                shortcut: StandardKey.Open
                onTriggered: Conductor.showOpenFileDialog()
            }
            Menu {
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
        Menu {
            title: qsTr("&View")
            Action {
                id: toggleKeyboardAction
                text: qsTr("&Keyboard")
                checkable: true
                checked: Settings.keyboardVisible
                onToggled: Settings.keyboardVisible = checked
            }
            Action {
                id: toggleMidiAction
                text: qsTr("&MIDI")
                checkable: true
                checked: Settings.midiToolbarVisible
                onToggled: Settings.midiToolbarVisible = checked
            }
        }
        Menu {
            title: qsTr("&Options")
            Action {
                id: toggleHarpsichordAction
                text: qsTr("&Harpsichord Feedback")
                checkable: true
                checked: MidiManager.harpsichordFeedbackEnabled
                onTriggered: MidiManager.harpsichordFeedbackEnabled = !MidiManager.harpsichordFeedbackEnabled
            }
        }
        Menu {
            title: qsTr("?")
            Action {
                text: qsTr("&About")
                icon.name: "help-about-symbolic"
                onTriggered: aboutDialog.open()
            }
        }
    }

    AboutDialog {
        id: aboutDialog
        popupType: Popup.Window
    }

    SettingsErrorDialog {}

    header: ToolBar {
        contentItem: HeaderToolBarContent {
            scoreView: mainScoreView
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ToolBar {
            Layout.fillWidth: true
            visible: toggleMidiAction.checked

            contentItem: MidiToolBarContent {}
        }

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
