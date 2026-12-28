pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Dialogs

import Muse.Ui
import PianoBooster

ApplicationWindow {
    id: appWindow
    visible: true
    width: 800
    height: 600
    title: Conductor.scoreTitle.length > 0
           ? `${Qt.application.name} - ${Conductor.scoreTitle}`
           : Qt.application.name

    MainWindowBridge {
        window: appWindow
    }

    Component.onCompleted: {
        appWindow.contentItem.forceActiveFocus(Qt.ActiveWindowFocusReason);
        [appWindow.contentItem, appWindow.header].forEach((item) => {
            item?.Keys?.released?.connect((event) => {
                const key = event.key;
                if (key === Qt.Key_Back || (key === Qt.Key_Backspace && typeof activeFocusItem?.getText !== "function")) {
                    event.accepted = true;
                    if (drawer.visible) {
                        drawer.close();
                    } else if (pageStack.depth > 1) {
                        pageStack.pop();
                    } else {
                        appWindow.close();
                    }
                }
            });
        });
    }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.BackButton
        propagateComposedEvents: true
        onClicked: (event) => {
            if (event.button === Qt.BackButton) {
                if (drawer.visible) {
                    drawer.close();
                } else if (pageStack.depth > 1) {
                    pageStack.pop();
                }
            }
        }
    }

    header: AppToolBar {
        id: toolBar
        drawer: drawer
        pageStack: pageStack
    }

    AppDrawer {
        id: drawer
        pageStack: pageStack
        openFileDialog: openFileDialog
        aboutDialog: aboutDialog
        scoreView: (pageStack.currentItem as ScorePage)?.scoreView
    }

    StackView {
        id: pageStack
        anchors.fill: parent
        clip: true

        initialItem: ScorePage {
            id: initialScorePage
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
        popupType: Popup.Item
    }

    SettingsErrorDialog {}
}
