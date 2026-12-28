pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material

import PianoBooster

CustomDialog {
    id: settingsErrorDialog
    title: qsTr("Settings Error")
    standardButtons: Dialog.Ok
    implicitWidth: 480

    contentItem: Label {
        id: settingsErrorLabel
        text: Settings.errorMessage
        wrapMode: Text.WordWrap
    }

    function show(msg) {
        settingsErrorLabel.text = msg
        open()
    }

    Connections {
        target: Settings
        function onSettingsError(errorMessage) {
            settingsErrorDialog.show(errorMessage)
        }
    }

    Component.onCompleted: {
        if (Settings.hasError) {
            settingsErrorDialog.show(Settings.errorMessage)
        }
    }
}
