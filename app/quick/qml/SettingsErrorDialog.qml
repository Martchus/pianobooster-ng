pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material

import PianoBooster

CustomDialog {
    id: settingsErrorDialog
    title: qsTr("Error")
    standardButtons: Dialog.Ok
    implicitWidth: 480

    contentItem: Label {
        id: settingsErrorLabel
        text: Settings.errorMessage
        wrapMode: Text.WordWrap
    }

    function show(title, msg) {
        const fullMsg = title === qsTr("SoundFont Error")
            ? `${msg}\n\n${qsTr("You can download or configure a SoundFont in the MIDI settings.")}`
            : msg
        if (visible) {
            if (settingsErrorDialog.title !== title) {
                settingsErrorDialog.title = qsTr("Errors")
            }
            settingsErrorDialog.text += "\n\n" + fullMsg
        } else {
            settingsErrorDialog.title = title
            settingsErrorLabel.text = fullMsg
            open()
        }
    }

    Connections {
        target: Settings
        function onSettingsError(errorMessage) {
            settingsErrorDialog.show(qsTr("Settings Error"), errorMessage)
        }
        function onSoundFontError(errorMessage) {
            settingsErrorDialog.show(qsTr("SoundFont Error"), errorMessage)
        }
    }
    Connections {
        target: Conductor
        function onOpenFileError(filePath, errorMessage) {
            settingsErrorDialog.show(qsTr("File Error"), qsTr("Unable to open \"%1\": %2").arg(filePath, errorMessage))
        }
        function onConductorError(errorMessage) {
            settingsErrorDialog.show(qsTr("Conductor Error"), errorMessage)
        }
    }

    Component.onCompleted: {
        if (Settings.hasError) {
            settingsErrorDialog.show(qsTr("Settings Error"), Settings.errorMessage)
        }
        if (Settings.hasSoundFontError) {
            settingsErrorDialog.show(qsTr("SoundFont Error"), Settings.soundFontError)
        }
    }
}
