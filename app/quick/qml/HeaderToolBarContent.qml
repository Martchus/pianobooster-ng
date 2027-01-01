pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

Flow {
    id: headerToolBarContent
    spacing: 4

    property ScoreView scoreView
    signal openFileRequested()

    // Playback group
    GridLayout {
        flow: GridLayout.TopToBottom
        columnSpacing: 4
        rowSpacing: 2
        rows: 2
        Label {
            text: qsTr("Playback:")
        }
        RowLayout {
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "document-open-symbolic"
                text: qsTr("Open File")
                ToolTip.visible: hovered
                ToolTip.text: text
                onClicked: headerToolBarContent.openFileRequested()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: Conductor.isPlaying ? "media-playback-pause-symbolic" : "media-playback-start-symbolic"
                text: Conductor.isPlaying ? qsTr("Pause") : qsTr("Play")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore
                onClicked: Conductor.togglePlayPause()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "media-playback-stop-symbolic"
                text: qsTr("Stop")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore
                onClicked: Conductor.stop()
            }
        }
        ToolSeparator {
            Layout.rowSpan: 2
        }
    }

    // Practice settings group
    GridLayout {
        flow: GridLayout.TopToBottom
        columnSpacing: 4
        rowSpacing: 2
        rows: 2
        Label {
            text: qsTr("Mode:")
        }
        ComboBox {
            id: modeCombo
            model: ["Listen", "Play Along", "Follow You"]
            currentIndex: Conductor.playMode
            onActivated: function(index) {
                Conductor.playMode = index
            }
        }
        Label {
            text: qsTr("Instrument:")
            opacity: instrumentCombo.enabled ? 1.0 : 0.5
        }
        ComboBox {
            id: instrumentCombo
            model: Conductor.availableInstruments
            currentIndex: Conductor.currentInstrumentIndex
            enabled: Conductor.hasScore && Conductor.availableInstruments.length > 1
            onActivated: function(index) {
                Conductor.currentInstrumentIndex = index
            }
        }
        Label {
            text: qsTr("Hand:")
            opacity: handCombo.enabled ? 1.0 : 0.5
        }
        ComboBox {
            id: handCombo
            model: ["Both", "Right", "Left"]
            currentIndex: Conductor.practiceHand
            enabled: Conductor.playMode !== 0 && Conductor.selectedInstrumentStaffCount > 1
            onActivated: function(index) {
                Conductor.practiceHand = index
            }
        }
        ToolSeparator {
            Layout.rowSpan: 2
        }
    }

    // Transpose group
    GridLayout {
        flow: GridLayout.TopToBottom
        columnSpacing: 4
        rowSpacing: 2
        rows: 2
        Label {
            text: qsTr("Transpose: %1%2").arg(Conductor.transposeOffset > 0 ? "+" : "").arg(Conductor.transposeOffset)
        }
        RowLayout {
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "list-remove-symbolic"
                text: qsTr("Transpose Down (♭)")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore && Conductor.transposeOffset > -12
                onClicked: Conductor.transposeDown()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "list-add-symbolic"
                text: qsTr("Transpose Up (♯)")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore && Conductor.transposeOffset < 12
                onClicked: Conductor.transposeUp()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "edit-reset-symbolic"
                text: qsTr("Reset Transpose")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore && Conductor.transposeOffset !== 0
                onClicked: Conductor.resetTranspose()
            }
        }
        ToolSeparator {
            Layout.rowSpan: 2
        }
    }

    // View and zoom group
    GridLayout {
        flow: GridLayout.TopToBottom
        columnSpacing: 4
        rowSpacing: 2
        rows: 2
        Label {
            text: qsTr("View:")
        }
        RowLayout {
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: Conductor.viewMode === 1 ? "view-media-playlist-symbolic" : "view-continuous-symbolic"
                text: Conductor.viewMode === 1 ? qsTr("Page View") : qsTr("Single Line")
                ToolTip.visible: hovered
                ToolTip.text: Conductor.viewMode === 1 ? qsTr("Switch to Page View") : qsTr("Switch to Single Line View")
                onClicked: Conductor.viewMode = Conductor.viewMode === 1 ? 0 : 1
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "zoom-out-symbolic"
                text: qsTr("Zoom Out")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore
                onClicked: headerToolBarContent.scoreView?.zoomOut()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "zoom-in-symbolic"
                text: qsTr("Zoom In")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore
                onClicked: headerToolBarContent.scoreView?.zoomIn()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "view-zoom-fit-width-symbolic"
                text: qsTr("Fit Width")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: headerToolBarContent.scoreView?.canZoomToPageWidth ?? false
                onClicked: headerToolBarContent.scoreView?.zoomToPageWidth()
            }
        }
        ToolSeparator {
            Layout.rowSpan: 2
        }
    }

    // Tempo group
    GridLayout {
        flow: GridLayout.TopToBottom
        columnSpacing: 4
        rowSpacing: 2
        rows: 2
        Label {
            text: qsTr("Tempo: %1%").arg(Math.round(Conductor.tempoMultiplier * 100))
        }
        Slider {
            id: tempoSlider
            from: 0.2
            to: 2.0
            value: Conductor.tempoMultiplier
            stepSize: 0.05
            onMoved: Conductor.tempoMultiplier = value
        }
    }
}
