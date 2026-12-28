pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material

import PianoBooster

Rectangle {
    id: pianoKeyboard
    implicitHeight: 95
    color: "#181818"
    border.color: "#2C2C2C"
    border.width: 1
    clip: true

    readonly property real whiteKeyWidth: width / 52.0
    readonly property real blackKeyWidth: Math.max(whiteKeyWidth * 0.65, 8.0)
    readonly property real blackKeyHeight: height * 0.62

    readonly property var whiteKeys: [
        { pitch: 21, name: "A0" }, { pitch: 23, name: "B0" },
        { pitch: 24, name: "C1" }, { pitch: 26, name: "D1" }, { pitch: 28, name: "E1" }, { pitch: 29, name: "F1" }, { pitch: 31, name: "G1" }, { pitch: 33, name: "A1" }, { pitch: 35, name: "B1" },
        { pitch: 36, name: "C2" }, { pitch: 38, name: "D2" }, { pitch: 40, name: "E2" }, { pitch: 41, name: "F2" }, { pitch: 43, name: "G2" }, { pitch: 45, name: "A2" }, { pitch: 47, name: "B2" },
        { pitch: 48, name: "C3" }, { pitch: 50, name: "D3" }, { pitch: 52, name: "E3" }, { pitch: 53, name: "F3" }, { pitch: 55, name: "G3" }, { pitch: 57, name: "A3" }, { pitch: 59, name: "B3" },
        { pitch: 60, name: "C4" }, { pitch: 62, name: "D4" }, { pitch: 64, name: "E4" }, { pitch: 65, name: "F4" }, { pitch: 67, name: "G4" }, { pitch: 69, name: "A4" }, { pitch: 71, name: "B4" },
        { pitch: 72, name: "C5" }, { pitch: 74, name: "D5" }, { pitch: 76, name: "E5" }, { pitch: 77, name: "F5" }, { pitch: 79, name: "G5" }, { pitch: 81, name: "A5" }, { pitch: 83, name: "B5" },
        { pitch: 84, name: "C6" }, { pitch: 86, name: "D6" }, { pitch: 88, name: "E6" }, { pitch: 89, name: "F6" }, { pitch: 91, name: "G6" }, { pitch: 93, name: "A6" }, { pitch: 95, name: "B6" },
        { pitch: 96, name: "C7" }, { pitch: 98, name: "D7" }, { pitch: 100, name: "E7" }, { pitch: 101, name: "F7" }, { pitch: 103, name: "G7" }, { pitch: 105, name: "A7" }, { pitch: 107, name: "B7" },
        { pitch: 108, name: "C8" }
    ]

    readonly property var blackKeys: [
        { pitch: 22, whiteIndex: 1 },
        { pitch: 25, whiteIndex: 3 }, { pitch: 27, whiteIndex: 4 }, { pitch: 30, whiteIndex: 6 }, { pitch: 32, whiteIndex: 7 }, { pitch: 34, whiteIndex: 8 },
        { pitch: 37, whiteIndex: 10 }, { pitch: 39, whiteIndex: 11 }, { pitch: 42, whiteIndex: 13 }, { pitch: 44, whiteIndex: 14 }, { pitch: 46, whiteIndex: 15 },
        { pitch: 49, whiteIndex: 17 }, { pitch: 51, whiteIndex: 18 }, { pitch: 54, whiteIndex: 20 }, { pitch: 56, whiteIndex: 21 }, { pitch: 58, whiteIndex: 22 },
        { pitch: 61, whiteIndex: 24 }, { pitch: 63, whiteIndex: 25 }, { pitch: 66, whiteIndex: 27 }, { pitch: 68, whiteIndex: 28 }, { pitch: 70, whiteIndex: 29 },
        { pitch: 73, whiteIndex: 31 }, { pitch: 75, whiteIndex: 32 }, { pitch: 78, whiteIndex: 34 }, { pitch: 80, whiteIndex: 35 }, { pitch: 82, whiteIndex: 36 },
        { pitch: 85, whiteIndex: 38 }, { pitch: 87, whiteIndex: 39 }, { pitch: 90, whiteIndex: 41 }, { pitch: 92, whiteIndex: 42 }, { pitch: 94, whiteIndex: 43 },
        { pitch: 97, whiteIndex: 45 }, { pitch: 99, whiteIndex: 46 }, { pitch: 102, whiteIndex: 48 }, { pitch: 104, whiteIndex: 49 }, { pitch: 106, whiteIndex: 50 }
    ]

    // 52 White keys
    Repeater {
        model: pianoKeyboard.whiteKeys

        delegate: Rectangle {
            id: whiteKey
            required property int index
            required property var modelData
            property int pitch: modelData.pitch
            property bool isExpected: Conductor.expectedNotes.indexOf(pitch) !== -1

            x: index * pianoKeyboard.whiteKeyWidth
            y: 0
            width: Math.ceil(pianoKeyboard.whiteKeyWidth)
            height: pianoKeyboard.height
            color: {
                if (whiteMouseArea.pressed) return "#64B5F6"
                if (isExpected) return "#2979FF"
                return "#F5F5F5"
            }
            border.color: "#333333"
            border.width: 1
            z: 1

            MouseArea {
                id: whiteMouseArea
                anchors.fill: parent
                onPressed: MidiManager.playKeyboardNote(whiteKey.pitch, 100, true)
                onReleased: MidiManager.playKeyboardNote(whiteKey.pitch, 0, false)
            }

            Label {
                anchors.bottom: parent.bottom
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottomMargin: 4
                text: whiteKey.modelData.name && whiteKey.modelData.name.startsWith("C") ? whiteKey.modelData.name : ""
                font.pixelSize: 9
                font.bold: whiteKey.modelData.name === "C4"
                color: whiteKey.isExpected ? "#FFFFFF" : (whiteKey.modelData.name === "C4" ? "#2979FF" : "#999999")
                visible: text.length > 0
            }
        }
    }

    // 36 Black keys
    Repeater {
        model: pianoKeyboard.blackKeys

        delegate: Rectangle {
            id: blackKey
            required property var modelData
            property int pitch: modelData.pitch
            property bool isExpected: Conductor.expectedNotes.indexOf(pitch) !== -1

            x: modelData.whiteIndex * pianoKeyboard.whiteKeyWidth - (pianoKeyboard.blackKeyWidth / 2.0)
            y: 0
            width: pianoKeyboard.blackKeyWidth
            height: pianoKeyboard.blackKeyHeight
            radius: 2
            color: {
                if (blackMouseArea.pressed) return "#64B5F6"
                if (isExpected) return "#2979FF"
                return "#1A1A1A"
            }
            border.color: "#000000"
            border.width: 1
            z: 2

            MouseArea {
                id: blackMouseArea
                anchors.fill: parent
                onPressed: MidiManager.playKeyboardNote(blackKey.pitch, 100, true)
                onReleased: MidiManager.playKeyboardNote(blackKey.pitch, 0, false)
            }
        }
    }
}
