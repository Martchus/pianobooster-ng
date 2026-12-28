pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

Flow {
    id: midiToolBarContent
    spacing: 4

    RowLayout {
        spacing: 4
        Label {
            text: qsTr("MIDI In:")
        }
        ComboBox {
            id: midiCombo
            Layout.preferredWidth: 220
            model: MidiManager.availableDevices
            currentIndex: MidiManager.currentDevice.length > 0
                          ? model.indexOf(MidiManager.currentDevice)
                          : 0
            onActivated: (index) => MidiManager.connectDeviceByIndex(index)
        }
        ToolSeparator {}
    }
    RowLayout {
        spacing: 4
        Label {
            text: qsTr("MIDI Out:")
        }
        ComboBox {
            id: midiOutCombo
            Layout.preferredWidth: 220
            model: MidiManager.availableOutputDevices
            currentIndex: MidiManager.currentOutputDevice.length > 0
                          ? model.indexOf(MidiManager.currentOutputDevice)
                          : 0
            onActivated: (index) => MidiManager.connectOutputDeviceByIndex(index)
        }
        ToolSeparator {}
    }
    ColumnLayout {
        spacing: 2
        Label {
            text: qsTr("MIDI Gain: %1%").arg(Math.round(MidiManager.outputVelocityGain * 100))
        }
        Slider {
            id: midiGainSlider
            Layout.preferredWidth: 140
            from: 0.5
            to: 2.0
            stepSize: 0.05
            value: MidiManager.outputVelocityGain
            onMoved: MidiManager.outputVelocityGain = value
        }
    }
}
