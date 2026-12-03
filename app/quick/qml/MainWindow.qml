import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import MuseScore.NotationScene 1.0

ApplicationWindow {
    id: window
    visible: true
    width: 1200
    height: 800
    title: conductor && conductor.scoreTitle.length > 0
           ? "PianoBooster NG - " + conductor.scoreTitle
           : "PianoBooster NG"

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            spacing: 8

            ToolButton {
                text: "Open File"
                icon.name: "document-open"
                onClicked: fileDialog.open()
            }

            ToolSeparator {}

            ToolButton {
                text: conductor && conductor.isPlaying ? "Pause" : "Play"
                enabled: conductor && conductor.hasScore
                onClicked: conductor.togglePlayPause()
            }

            ToolButton {
                text: "Stop"
                enabled: conductor && conductor.hasScore
                onClicked: conductor.stop()
            }

            ToolSeparator {}

            Label {
                text: "Mode:"
            }

            ComboBox {
                id: modeCombo
                model: ["Play Along", "Follow You"]
                currentIndex: conductor ? conductor.playMode : 1
                onActivated: function(index) {
                    if (conductor) conductor.playMode = index;
                }
            }

            Label {
                text: "Hand:"
            }

            ComboBox {
                id: handCombo
                model: ["Both Hands", "Right Hand", "Left Hand"]
                currentIndex: conductor ? conductor.practiceHand : 0
                onActivated: function(index) {
                    if (conductor) conductor.practiceHand = index;
                }
            }

            ToolSeparator {}

            Label {
                text: "Key: " + (conductor && conductor.transposeOffset >= 0 ? "+" : "") + (conductor ? conductor.transposeOffset : 0)
            }

            ToolButton {
                text: "♭ (-)"
                enabled: conductor && conductor.hasScore
                onClicked: conductor.transposeDown()
            }

            ToolButton {
                text: "♯ (+)"
                enabled: conductor && conductor.hasScore
                onClicked: conductor.transposeUp()
            }

            ToolButton {
                text: "Reset"
                enabled: conductor && conductor.hasScore && conductor.transposeOffset !== 0
                onClicked: conductor.resetTranspose()
            }

            ToolSeparator {}

            ToolButton {
                text: conductor && conductor.viewMode === 1 ? "Page View" : "Single Line"
                checkable: true
                checked: conductor && conductor.viewMode === 1
                onClicked: {
                    if (conductor) {
                        conductor.viewMode = checked ? 1 : 0;
                    }
                }
            }

            ToolSeparator {}

            ToolButton {
                text: "🔍−"
                enabled: conductor && conductor.hasScore
                onClicked: notationView.zoomOut()
            }

            ToolButton {
                text: "🔍+"
                enabled: conductor && conductor.hasScore
                onClicked: notationView.zoomIn()
            }

            ToolButton {
                text: "Fit Width"
                enabled: conductor && conductor.hasScore
                onClicked: notationView.zoomToPageWidth()
            }

            ToolSeparator {}

            Label {
                text: "Tempo: " + Math.round((conductor ? conductor.tempoMultiplier : 1.0) * 100) + "%"
            }

            Slider {
                id: tempoSlider
                from: 0.2
                to: 2.0
                value: conductor ? conductor.tempoMultiplier : 1.0
                stepSize: 0.05
                onMoved: {
                    if (conductor) conductor.tempoMultiplier = value;
                }
            }

            Item {
                Layout.fillWidth: true
            }

            Label {
                text: "MIDI In:"
            }

            ComboBox {
                id: midiCombo
                model: midiManager ? midiManager.availableDevices : []
                currentIndex: midiManager && midiManager.currentDevice.length > 0
                              ? model.indexOf(midiManager.currentDevice)
                              : 0
                onActivated: function(index) {
                    if (midiManager) midiManager.connectDeviceByIndex(index);
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Score area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            PianoBoosterPaintView {
                id: notationView
                anchors.fill: parent
                focus: true

                Component.onCompleted: {
                    notationView.load();
                    notationView.forceFocusIn();
                }

                Connections {
                    target: conductor
                    function onScoreChanged() {
                        if (conductor.viewMode === 0) {
                            notationView.zoomToPageWidth();
                        } else {
                            notationView.centerOnLogicalRect(conductor.currentChordLogicalRect);
                        }
                    }
                    function onViewModeChanged() {
                        if (conductor.viewMode === 0) {
                            notationView.zoomToPageWidth();
                        } else {
                            notationView.centerOnLogicalRect(conductor.currentChordLogicalRect);
                        }
                    }
                    function onExpectedNoteChanged() {
                        if (conductor && conductor.hasScore) {
                            if (conductor.viewMode === 1) {
                                if (conductor.playMode === 1 || !conductor.isPlaying) {
                                    notationView.centerOnLogicalRect(conductor.currentChordLogicalRect);
                                }
                            } else {
                                notationView.ensureLogicalRectVisible(conductor.currentChordLogicalRect);
                            }
                        }
                        notationView.update();
                    }
                    function onNoteMatched() {
                        notationView.update();
                    }
                }

                Connections {
                    target: notationView
                    function onUserScrolled() {
                        if (conductor && conductor.viewMode === 1 && conductor.hasScore) {
                            conductor.seekToLogicalX(notationView.centerLogicalX());
                        }
                    }
                }

                // Central playback position marker for single line view
                Rectangle {
                    id: centerLineMarker
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: 3
                    color: "#2979FF"
                    opacity: 0.8
                    z: 5
                    visible: conductor && conductor.hasScore && conductor.viewMode === 1

                    // Top indicator head
                    Rectangle {
                        anchors.top: parent.top
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 9
                        height: 9
                        radius: 2
                        color: "#2979FF"
                        transform: Rotation { origin.x: 4.5; origin.y: 4.5; angle: 45 }
                    }

                    // Bottom indicator head
                    Rectangle {
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 9
                        height: 9
                        radius: 2
                        color: "#2979FF"
                        transform: Rotation { origin.x: 4.5; origin.y: 4.5; angle: 45 }
                    }
                }

                // Current note cursor overlay inside view (page view)
                Rectangle {
                    id: currentNoteMarker
                    color: "#2979FF"
                    opacity: 0.6
                    visible: conductor && conductor.hasScore && conductor.viewMode === 0 && conductor.currentChordLogicalRect.width > 0

                    // Keep mapped to notation view position
                    function updatePosition() {
                        if (!conductor || !conductor.hasScore) return;
                        var r = notationView.mapFromLogical(conductor.currentChordLogicalRect);
                        if (r.width > 0 && r.height > 0) {
                            currentNoteMarker.x = r.x;
                            currentNoteMarker.y = r.y;
                            currentNoteMarker.width = Math.max(r.width, 3);
                            currentNoteMarker.height = r.height;
                        }
                    }

                    Connections {
                        target: conductor
                        function onExpectedNoteChanged() {
                            currentNoteMarker.updatePosition();
                        }
                    }

                    Connections {
                        target: notationView
                        function onMatrixChanged() {
                            currentNoteMarker.updatePosition();
                        }
                    }
                }

                // Keyboard handling for practicing on PC keyboard without MIDI hardware
                Keys.onPressed: function(event) {
                    var pitch = keyToPitch(event.key);
                    if (pitch !== -1 && midiManager) {
                        midiManager.playKeyboardNote(pitch, 100, true);
                        event.accepted = true;
                    }
                }

                Keys.onReleased: function(event) {
                    var pitch = keyToPitch(event.key);
                    if (pitch !== -1 && midiManager) {
                        midiManager.playKeyboardNote(pitch, 0, false);
                        event.accepted = true;
                    }
                }
            }

            ScrollBar {
                id: vScrollBar
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                orientation: Qt.Vertical
                size: notationView.verticalScrollbarSize
                position: notationView.startVerticalScrollPosition
                visible: size < 1.0
                onPositionChanged: {
                    if (pressed) {
                        notationView.scrollVertical(position);
                    }
                }
            }

            ScrollBar {
                id: hScrollBar
                anchors.left: parent.left
                anchors.right: vScrollBar.left
                anchors.bottom: parent.bottom
                orientation: Qt.Horizontal
                size: notationView.horizontalScrollbarSize
                position: notationView.startHorizontalScrollPosition
                visible: size < 1.0
                onPositionChanged: {
                    if (pressed) {
                        notationView.scrollHorizontal(position);
                        if (conductor && conductor.viewMode === 1 && conductor.hasScore) {
                            conductor.seekToLogicalX(notationView.centerLogicalX());
                        }
                    }
                }
            }

            // Practice feedback HUD overlay (top right)
            Rectangle {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 12
                width: 220
                height: 100
                radius: 8
                color: "#CC202020"
                border.color: "#40FFFFFF"
                border.width: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4

                    RowLayout {
                        Label {
                            text: "Expected:"
                            color: "#BBBBBB"
                            font.pixelSize: 12
                        }
                        Label {
                            text: conductor && conductor.currentChordName.length > 0
                                  ? conductor.currentChordName
                                  : "-"
                            color: "#00E676"
                            font.pixelSize: 14
                            font.bold: true
                        }
                    }

                    RowLayout {
                        Label {
                            text: "Rating:"
                            color: "#BBBBBB"
                            font.pixelSize: 12
                        }
                        Label {
                            text: rating ? Math.round(rating.rating) + "%" : "100%"
                            color: "#FFFFFF"
                            font.pixelSize: 13
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: rating ? (rating.playedNotes + " / " + rating.totalNotes) : "0 / 0"
                            color: "#888888"
                            font.pixelSize: 11
                        }
                    }

                    // Accuracy meter bar
                    RowLayout {
                        spacing: 6
                        Label {
                            text: "Accuracy:"
                            color: "#BBBBBB"
                            font.pixelSize: 11
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 10
                            radius: 5
                            color: "#444444"

                            Rectangle {
                                width: parent.width * (rating ? rating.accuracy : 0.5)
                                height: parent.height
                                radius: 5
                                color: rating ? rating.accuracyColor : "#FF9966"
                            }
                        }
                    }
                }
            }
        }

        // On-screen piano keyboard bar
        Rectangle {
            Layout.fillWidth: true
            height: 90
            color: "#181818"
            border.color: "#2C2C2C"
            border.width: 1

            ListView {
                id: pianoKeysView
                anchors.fill: parent
                orientation: ListView.Horizontal
                interactive: false
                boundsBehavior: Flickable.StopAtBounds

                // Render 5 octaves: C2 (36) to B6 (95) -> 60 keys
                model: 60

                delegate: Item {
                    id: keyDelegate
                    property int pitch: 36 + index
                    property int noteInOctave: pitch % 12
                    property bool isBlack: noteInOctave === 1 || noteInOctave === 3 || noteInOctave === 6 || noteInOctave === 8 || noteInOctave === 10
                    property bool isExpected: conductor && conductor.expectedNotes.indexOf(pitch) !== -1

                    width: window.width / 42
                    height: parent.height

                    Rectangle {
                        anchors.top: parent.top
                        anchors.left: parent.left
                        width: parent.width - 1
                        height: keyDelegate.isBlack ? parent.height * 0.6 : parent.height
                        color: {
                            if (keyMouseArea.pressed) return "#64B5F6";
                            if (keyDelegate.isExpected) return "#2979FF";
                            return keyDelegate.isBlack ? "#1A1A1A" : "#F5F5F5";
                        }
                        border.color: "#333333"
                        border.width: 1
                        z: keyDelegate.isBlack ? 2 : 1

                        MouseArea {
                            id: keyMouseArea
                            anchors.fill: parent
                            onPressed: {
                                if (midiManager) {
                                    midiManager.playKeyboardNote(keyDelegate.pitch, 100, true);
                                }
                            }
                            onReleased: {
                                if (midiManager) {
                                    midiManager.playKeyboardNote(keyDelegate.pitch, 0, false);
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    FileDialog {
        id: fileDialog
        title: "Select Score or MIDI file"
        nameFilters: [
            "Music files (*.mid *.midi *.mscz *.mscx *.musicxml *.mxl)",
            "MIDI files (*.mid *.midi)",
            "MuseScore files (*.mscz *.mscx)",
            "MusicXML files (*.musicxml *.mxl)",
            "All files (*)"
        ]
        onAccepted: {
            if (conductor) {
                conductor.openFile(fileDialog.selectedFile);
            }
        }
    }

    // Helper mapping PC keyboard keys to MIDI pitches (Middle C = C4 = 60)
    function keyToPitch(key) {
        switch (key) {
            case Qt.Key_A: return 60; // C4
            case Qt.Key_W: return 61; // C#4
            case Qt.Key_S: return 62; // D4
            case Qt.Key_E: return 63; // D#4
            case Qt.Key_D: return 64; // E4
            case Qt.Key_F: return 65; // F4
            case Qt.Key_T: return 66; // F#4
            case Qt.Key_G: return 67; // G4
            case Qt.Key_Y: return 68; // G#4
            case Qt.Key_H: return 69; // A4
            case Qt.Key_U: return 70; // A#4
            case Qt.Key_J: return 71; // B4
            case Qt.Key_K: return 72; // C5
            case Qt.Key_O: return 73; // C#5
            case Qt.Key_L: return 74; // D5
            case Qt.Key_P: return 75; // D#5
            case Qt.Key_Semicolon: return 76; // E5
            default: return -1;
        }
    }
}
