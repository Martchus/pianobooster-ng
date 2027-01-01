pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

Item {
    id: scoreView
    clip: true

    property bool userScrolling: false
    readonly property alias notationView: paintView

    function zoomIn() {
        paintView.zoomIn()
    }

    function zoomOut() {
        paintView.zoomOut()
    }

    function zoomToPageWidth() {
        paintView.zoomToPageWidth()
    }

    PianoBoosterPaintView {
        id: paintView
        practiceConductor: Conductor
        anchors.fill: scoreView
        focus: true
        readOnly: true

        Component.onCompleted: {
            paintView.load()
            paintView.forceFocusIn()
        }

        onWidthChanged: recenterCurrentChord()
        onHeightChanged: recenterCurrentChord()

        function recenterCurrentChord() {
            if (Conductor.hasScore && Conductor.viewMode === 1) {
                centerOnLogicalRect(Conductor.currentChordLogicalRect)
            }
        }

        Connections {
            target: Conductor
            function onScoreChanged() {
                if (!Conductor.hasScore) return
                if (Conductor.viewMode === 0) {
                    paintView.zoomToPageWidth()
                } else {
                    paintView.centerOnLogicalRect(Conductor.currentChordLogicalRect)
                }
            }
            function onViewModeChanged() {
                if (!Conductor.hasScore) return
                if (Conductor.viewMode === 0) {
                    paintView.zoomToPageWidth()
                } else {
                    paintView.centerOnLogicalRect(Conductor.currentChordLogicalRect)
                }
            }
            function onStopped() {
                if (Conductor.viewMode === 1) {
                    paintView.centerOnLogicalRect(Conductor.currentChordLogicalRect)
                }
                paintView.update()
            }
            function onExpectedNoteChanged() {
                if (Conductor.hasScore) {
                    if (Conductor.viewMode === 1) {
                        if (Conductor.playMode === 1 && !Conductor.isPlaying && !scoreView.userScrolling) {
                            paintView.centerOnLogicalRect(Conductor.currentChordLogicalRect)
                        }
                    } else {
                        paintView.ensureLogicalRectVisible(Conductor.currentChordLogicalRect)
                    }
                }
                paintView.update()
            }
            function onNoteMatched() {
                paintView.update()
            }
            function onWrongNotesChanged() {
                paintView.update()
            }
        }

        Connections {
            target: paintView
            function onUserScrolled() {
                if (Conductor.viewMode === 1 && Conductor.hasScore) {
                    Conductor.seekToLogicalX(paintView.centerLogicalX())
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
            visible: Conductor.hasScore && Conductor.viewMode === 1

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
            visible: Conductor.hasScore && Conductor.viewMode === 0 && Conductor.currentChordLogicalRect.width > 0

            // Keep mapped to notation view position
            function updatePosition() {
                if (!Conductor.hasScore) return
                const r = paintView.mapFromLogical(Conductor.currentChordLogicalRect)
                if (r.width > 0 && r.height > 0) {
                    currentNoteMarker.x = r.x
                    currentNoteMarker.y = r.y
                    currentNoteMarker.width = Math.max(r.width, 3)
                    currentNoteMarker.height = r.height
                }
            }

            Connections {
                target: Conductor
                function onExpectedNoteChanged() {
                    currentNoteMarker.updatePosition()
                }
            }

            Connections {
                target: paintView
                function onMatrixChanged() {
                    currentNoteMarker.updatePosition()
                }
            }
        }

        // Keyboard handling for practicing on PC keyboard without MIDI hardware
        Keys.onPressed: (event) => event.accepted = MidiManager.playKeyboardNoteByKey(event.key)
        Keys.onReleased: (event) => event.accepted = MidiManager.playKeyboardNoteByKey(event.key, false)
    }

    ScrollBar {
        id: vScrollBar
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        orientation: Qt.Vertical
        size: paintView.verticalScrollbarSize
        position: paintView.startVerticalScrollPosition
        visible: size < 1.0
        onPositionChanged: pressed && paintView.scrollVertical(position)
    }

    ScrollBar {
        id: hScrollBar
        anchors.left: parent.left
        anchors.right: vScrollBar.left
        anchors.bottom: parent.bottom
        orientation: Qt.Horizontal

        readonly property bool usePracticeRange: Conductor.hasScore && Conductor.viewMode === 1
        readonly property real practiceSpan: usePracticeRange
                                              ? Math.max(Conductor.lastChordLogicalCenterX - Conductor.firstChordLogicalCenterX, 0)
                                              : 0
        readonly property real fullSpan: practiceSpan + paintView.viewport.width
        readonly property real practiceThumbSize: fullSpan > 0
                                                  ? Math.min(1.0, paintView.viewport.width / fullSpan)
                                                  : 0
        readonly property real minViewportLeft: usePracticeRange
                                                ? Conductor.firstChordLogicalCenterX - paintView.viewport.width / 2.0
                                                : 0

        function practicePosition() {
            if (!usePracticeRange || fullSpan <= 0) {
                return 0
            }
            const p = (paintView.viewport.x - minViewportLeft) / fullSpan
            return Math.max(0, Math.min(1 - practiceThumbSize, p))
        }

        size: usePracticeRange ? practiceThumbSize : paintView.horizontalScrollbarSize
        position: usePracticeRange ? practicePosition() : paintView.startHorizontalScrollPosition
        visible: size < 1.0
        onPressedChanged: scoreView.userScrolling = pressed
        onPositionChanged: {
            if (!pressed) {
                return
            }
            if (usePracticeRange) {
                const targetLeft = minViewportLeft + position * fullSpan
                paintView.moveCanvas(paintView.viewport.x - targetLeft, 0)
                Conductor.seekToLogicalX(paintView.centerLogicalX())
            } else {
                paintView.scrollHorizontal(position)
                if (Conductor.viewMode === 1 && Conductor.hasScore) {
                    Conductor.seekToLogicalX(paintView.centerLogicalX())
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
        visible: Conductor.hasScore && Conductor.playMode !== 0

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
                    text: Conductor.currentChordName.length > 0
                          ? Conductor.currentChordName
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
                    text: Math.round(Rating.rating) + "%"
                    color: "#FFFFFF"
                    font.pixelSize: 13
                    font.bold: true
                }
                Item { Layout.fillWidth: true }
                Label {
                    text: Rating.playedNotes + " / " + Rating.totalNotes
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
                    implicitHeight: 10
                    Layout.preferredHeight: 10
                    radius: 5
                    color: "#444444"

                    Rectangle {
                        width: parent.width * Rating.accuracy
                        height: parent.height
                        radius: 5
                        color: Rating.accuracyColor
                    }
                }
            }
        }
    }
}
