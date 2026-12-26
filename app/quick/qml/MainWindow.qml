import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Muse.Ui
import MuseScore.NotationScene 1.0

ApplicationWindow {
    id: window
    visible: true
    width: 1200
    height: 800
    property bool userScrolling: false
    title: conductor?.scoreTitle.length > 0
           ? `${Qt.application.name} - ${conductor.scoreTitle}`
           : Qt.application.name

    // The notation view relies on IMainWindow::screen() for its GUI scaling.
    // Without this bridge the main window is not associated with the QML window,
    // so guiScaling() falls back to 1 and the score is painted at the wrong scale.
    MainWindowBridge {
        window: window
    }

    menuBar: MenuBar {
        Menu {
            title: qsTr("&File")
            Action {
                text: qsTr("&Open...")
                icon.name: "document-open-symbolic"
                shortcut: StandardKey.Open
                onTriggered: conductor.showOpenFileDialog()
            }
            Menu {
                id: recentMenu
                title: qsTr("&Recent")
                icon.name: "document-open-recent-symbolic"
                enabled: settings && settings.recentFiles.length > 0

                Instantiator {
                    model: settings ? settings.recentFiles : []
                    delegate: Action {
                        required property string modelData
                        text: modelData.replace(/&/g, "&&")
                        onTriggered: conductor.openFilePath(modelData)
                    }
                    onObjectAdded: function(index, object) {
                        recentMenu.insertAction(index, object);
                    }
                    onObjectRemoved: function(index, object) {
                        recentMenu.removeAction(object);
                    }
                }

                MenuSeparator {
                    visible: settings && settings.recentFiles.length > 0
                }

                Action {
                    text: qsTr("&Clear")
                    icon.name: "edit-clear-symbolic"
                    enabled: settings && settings.recentFiles.length > 0
                    onTriggered: settings.clearRecentFiles()
                }
            }
        }
        Menu {
            title: qsTr("&View")
            Action {
                id: toggleKeyboardAction
                text: qsTr("&Keyboard")
                checkable: true
                checked: settings ? settings.keyboardVisible : true
                onToggled: {
                    if (settings) {
                        settings.keyboardVisible = checked;
                    }
                }
            }
            Action {
                id: toggleMidiAction
                text: qsTr("&MIDI")
                checkable: true
                checked: settings ? settings.midiToolbarVisible : true
                onToggled: {
                    if (settings) {
                        settings.midiToolbarVisible = checked;
                    }
                }
            }
        }
        Menu {
            title: qsTr("&Options")
            Action {
                id: toggleHarpsichordAction
                text: qsTr("&Harpsichord Feedback")
                checkable: true
                checked: midiManager ? midiManager.harpsichordFeedbackEnabled : true
                onTriggered: {
                    if (midiManager) {
                        midiManager.harpsichordFeedbackEnabled = !midiManager.harpsichordFeedbackEnabled;
                    }
                }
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

    Dialog {
        id: aboutDialog
        title: qsTr("About %1").arg(Qt.application.name || appInfo.name)
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok
        width: Math.min(parent.width - 40, 420)

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            RowLayout {
                spacing: 16
                Layout.alignment: Qt.AlignHCenter

                Image {
                    source: "qrc:/pianobooster/resources/pianobooster.svg"
                    sourceSize.width: 64
                    sourceSize.height: 64
                    Layout.preferredWidth: 64
                    Layout.preferredHeight: 64
                }

                ColumnLayout {
                    spacing: 4
                    Label {
                        text: Qt.application.name || appInfo.name
                        font.bold: true
                        font.pixelSize: 18
                    }
                    Label {
                        text: qsTr("Version %1").arg(Qt.application.version || appInfo.version)
                        color: "#888888"
                        font.pixelSize: 12
                    }
                }
            }

            Label {
                text: appInfo.description
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
            }

            Label {
                text: qsTr("Author: %1").arg(appInfo.author)
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                color: "#AAAAAA"
                font.pixelSize: 12
            }

            Label {
                text: `<a href=\"${appInfo.url}\">${appInfo.url}</a>`
                onLinkActivated: function(link) { Qt.openUrlExternally(link) }
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 12
                textFormat: Text.StyledText
            }
        }
    }

    Dialog {
        id: settingsErrorDialog
        title: qsTr("Settings Error")
        anchors.centerIn: parent
        modal: true
        standardButtons: Dialog.Ok
        width: Math.min(parent.width - 40, 480)

        Label {
            id: settingsErrorLabel
            anchors.fill: parent
            text: settings ? settings.errorMessage : ""
            wrapMode: Text.WordWrap
        }

        function show(msg) {
            settingsErrorLabel.text = msg;
            open();
        }
    }

    Connections {
        target: settings
        function onSettingsError(errorMessage) {
            settingsErrorDialog.show(errorMessage);
        }
    }

    Component.onCompleted: {
        if (settings && settings.hasError) {
            settingsErrorDialog.show(settings.errorMessage);
        }
    }

    header: ToolBar {
        contentItem: Flow {
            spacing: 4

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
                        onClicked: conductor.showOpenFileDialog()
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: conductor && conductor.isPlaying ? "media-playback-pause-symbolic" : "media-playback-start-symbolic"
                        text: conductor && conductor.isPlaying ? qsTr("Pause") : qsTr("Play")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore
                        onClicked: conductor.togglePlayPause()
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "media-playback-stop-symbolic"
                        text: qsTr("Stop")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore
                        onClicked: conductor.stop()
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
                    currentIndex: conductor ? conductor.playMode : 2
                    onActivated: function(index) {
                        if (conductor) conductor.playMode = index;
                    }
                }

                Label {
                    text: qsTr("Instrument:")
                    opacity: instrumentCombo.enabled ? 1.0 : 0.5
                }
                ComboBox {
                    id: instrumentCombo
                    model: conductor ? conductor.availableInstruments : []
                    currentIndex: conductor ? conductor.currentInstrumentIndex : 0
                    enabled: conductor && conductor.hasScore && conductor.availableInstruments.length > 1
                    onActivated: function(index) {
                        if (conductor) conductor.currentInstrumentIndex = index;
                    }
                }

                Label {
                    text: qsTr("Hand:")
                    opacity: handCombo.enabled ? 1.0 : 0.5
                }
                ComboBox {
                    id: handCombo
                    model: ["Both", "Right", "Left"]
                    currentIndex: conductor ? conductor.practiceHand : 0
                    enabled: conductor ? conductor.playMode !== 0 && conductor.selectedInstrumentStaffCount > 1 : true
                    onActivated: function(index) {
                        if (conductor) conductor.practiceHand = index;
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
                    text: qsTr("Key: %1%2").arg(conductor && conductor.transposeOffset > 0 ? "+" : "").arg(conductor ? conductor.transposeOffset : 0)
                }

                RowLayout {
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "list-remove-symbolic"
                        text: qsTr("Transpose Down (♭)")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore && conductor.transposeOffset > -12
                        onClicked: conductor.transposeDown()
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "list-add-symbolic"
                        text: qsTr("Transpose Up (♯)")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore && conductor.transposeOffset < 12
                        onClicked: conductor.transposeUp()
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "edit-reset-symbolic"
                        text: qsTr("Reset Transpose")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore && conductor.transposeOffset !== 0
                        onClicked: conductor.resetTranspose()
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
                        icon.name: conductor && conductor.viewMode === 1 ? "view-media-playlist-symbolic" : "view-continuous-symbolic"
                        text: conductor && conductor.viewMode === 1 ? qsTr("Page View") : qsTr("Single Line")
                        ToolTip.visible: hovered
                        ToolTip.text: conductor && conductor.viewMode === 1 ? qsTr("Switch to Page View") : qsTr("Switch to Single Line View")
                        onClicked: {
                            if (conductor) {
                                conductor.viewMode = conductor.viewMode === 1 ? 0 : 1;
                            }
                        }
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "zoom-out-symbolic"
                        text: qsTr("Zoom Out")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore
                        onClicked: notationView.zoomOut()
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "zoom-in-symbolic"
                        text: qsTr("Zoom In")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore
                        onClicked: notationView.zoomIn()
                    }
                    ToolButton {
                        display: AbstractButton.IconOnly
                        icon.name: "view-zoom-fit-width-symbolic"
                        text: qsTr("Fit Width")
                        ToolTip.visible: hovered
                        ToolTip.text: text
                        enabled: conductor && conductor.hasScore
                        onClicked: notationView.zoomToPageWidth()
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
                    text: qsTr("Tempo: %1%").arg(Math.round((conductor ? conductor.tempoMultiplier : 1.0) * 100))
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
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ToolBar {
            Layout.fillWidth: true
            visible: toggleMidiAction.checked

            contentItem: Flow {
                spacing: 4
                RowLayout {
                    spacing: 4
                    Label {
                        text: qsTr("MIDI In:")
                    }
                    ComboBox {
                        id: midiCombo
                        Layout.preferredWidth: 220
                        model: midiManager ? midiManager.availableDevices : []
                        currentIndex: midiManager && midiManager.currentDevice.length > 0
                                      ? model.indexOf(midiManager.currentDevice)
                                      : 0
                        onActivated: function(index) {
                            if (midiManager) midiManager.connectDeviceByIndex(index);
                        }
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
                        model: midiManager ? midiManager.availableOutputDevices : []
                        currentIndex: midiManager && midiManager.currentOutputDevice.length > 0
                                      ? model.indexOf(midiManager.currentOutputDevice)
                                      : 0
                        onActivated: function(index) {
                            if (midiManager) midiManager.connectOutputDeviceByIndex(index);
                        }
                    }
                    ToolSeparator {}
                }
                ColumnLayout {
                    spacing: 2
                    Label {
                        text: qsTr("MIDI Gain: %1%").arg(Math.round((midiManager ? midiManager.outputVelocityGain : 1.0) * 100))
                    }
                    Slider {
                        id: midiGainSlider
                        Layout.preferredWidth: 140
                        from: 0.5
                        to: 2.0
                        stepSize: 0.05
                        value: midiManager ? midiManager.outputVelocityGain : 1.0
                        onMoved: {
                            if (midiManager) midiManager.outputVelocityGain = value;
                        }
                    }
                }
            }
        }

        // Score area
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            PianoBoosterPaintView {
                id: notationView
                practiceConductor: conductor
                anchors.fill: parent
                focus: true

                Component.onCompleted: {
                    notationView.practiceConductor = conductor;
                    notationView.load();
                    notationView.forceFocusIn();
                }

                onWidthChanged: recenterCurrentChord()
                onHeightChanged: recenterCurrentChord()

                function recenterCurrentChord() {
                    if (conductor && conductor.hasScore && conductor.viewMode === 1) {
                        centerOnLogicalRect(conductor.currentChordLogicalRect);
                    }
                }

                Connections {
                    target: conductor
                    function onScoreChanged() {
                        if (!conductor || !conductor.hasScore) return;
                        if (conductor.viewMode === 0) {
                            notationView.zoomToPageWidth();
                        } else {
                            notationView.centerOnLogicalRect(conductor.currentChordLogicalRect);
                        }
                    }
                    function onViewModeChanged() {
                        if (!conductor || !conductor.hasScore) return;
                        if (conductor.viewMode === 0) {
                            notationView.zoomToPageWidth();
                        } else {
                            notationView.centerOnLogicalRect(conductor.currentChordLogicalRect);
                        }
                    }
                    function onStopped() {
                        if (conductor.viewMode === 1) {
                            notationView.centerOnLogicalRect(conductor.currentChordLogicalRect);
                        }
                    }
                    function onExpectedNoteChanged() {
                        if (conductor && conductor.hasScore) {
                            if (conductor.viewMode === 1) {
                                if (conductor.playMode === 1 && !conductor.isPlaying && !window.userScrolling) {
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
                    function onWrongNotesChanged() {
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

                readonly property bool usePracticeRange: conductor && conductor.hasScore && conductor.viewMode === 1
                readonly property real practiceSpan: usePracticeRange
                                                      ? Math.max(conductor.lastChordLogicalCenterX - conductor.firstChordLogicalCenterX, 0)
                                                      : 0
                readonly property real fullSpan: practiceSpan + notationView.viewport.width
                readonly property real practiceThumbSize: fullSpan > 0
                                                          ? Math.min(1.0, notationView.viewport.width / fullSpan)
                                                          : 0
                readonly property real minViewportLeft: usePracticeRange
                                                        ? conductor.firstChordLogicalCenterX - notationView.viewport.width / 2.0
                                                        : 0

                function practicePosition() {
                    if (!usePracticeRange || fullSpan <= 0) {
                        return 0;
                    }
                    var p = (notationView.viewport.x - minViewportLeft) / fullSpan;
                    return Math.max(0, Math.min(1 - practiceThumbSize, p));
                }

                size: usePracticeRange ? practiceThumbSize : notationView.horizontalScrollbarSize
                position: usePracticeRange ? practicePosition() : notationView.startHorizontalScrollPosition
                visible: size < 1.0
                onPressedChanged: window.userScrolling = pressed
                onPositionChanged: {
                    if (!pressed) {
                        return;
                    }
                    if (usePracticeRange) {
                        var targetLeft = minViewportLeft + position * fullSpan;
                        notationView.moveCanvas(notationView.viewport.x - targetLeft, 0);
                        conductor.seekToLogicalX(notationView.centerLogicalX());
                    } else {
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
                visible: conductor && conductor.hasScore && conductor.playMode !== 0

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

        // On-screen piano keyboard bar (88 keys: A0 (21) to C8 (108))
        Rectangle {
            id: pianoKeyboard
            Layout.fillWidth: true
            height: 95
            visible: toggleKeyboardAction.checked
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
                    property int pitch: modelData.pitch
                    property bool isExpected: conductor && conductor.expectedNotes.indexOf(pitch) !== -1

                    x: index * pianoKeyboard.whiteKeyWidth
                    y: 0
                    width: Math.ceil(pianoKeyboard.whiteKeyWidth)
                    height: pianoKeyboard.height
                    color: {
                        if (whiteMouseArea.pressed) return "#64B5F6";
                        if (isExpected) return "#2979FF";
                        return "#F5F5F5";
                    }
                    border.color: "#333333"
                    border.width: 1
                    z: 1

                    MouseArea {
                        id: whiteMouseArea
                        anchors.fill: parent
                        onPressed: {
                            if (midiManager) {
                                midiManager.playKeyboardNote(whiteKey.pitch, 100, true);
                            }
                        }
                        onReleased: {
                            if (midiManager) {
                                midiManager.playKeyboardNote(whiteKey.pitch, 0, false);
                            }
                        }
                    }

                    Label {
                        anchors.bottom: parent.bottom
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottomMargin: 4
                        text: modelData.name && modelData.name.startsWith("C") ? modelData.name : ""
                        font.pixelSize: 9
                        font.bold: modelData.name === "C4"
                        color: whiteKey.isExpected ? "#FFFFFF" : (modelData.name === "C4" ? "#2979FF" : "#999999")
                        visible: text.length > 0
                    }
                }
            }

            // 36 Black keys
            Repeater {
                model: pianoKeyboard.blackKeys

                delegate: Rectangle {
                    id: blackKey
                    property int pitch: modelData.pitch
                    property bool isExpected: conductor && conductor.expectedNotes.indexOf(pitch) !== -1

                    x: modelData.whiteIndex * pianoKeyboard.whiteKeyWidth - (pianoKeyboard.blackKeyWidth / 2.0)
                    y: 0
                    width: pianoKeyboard.blackKeyWidth
                    height: pianoKeyboard.blackKeyHeight
                    radius: 2
                    color: {
                        if (blackMouseArea.pressed) return "#64B5F6";
                        if (isExpected) return "#2979FF";
                        return "#1A1A1A";
                    }
                    border.color: "#000000"
                    border.width: 1
                    z: 2

                    MouseArea {
                        id: blackMouseArea
                        anchors.fill: parent
                        onPressed: {
                            if (midiManager) {
                                midiManager.playKeyboardNote(blackKey.pitch, 100, true);
                            }
                        }
                        onReleased: {
                            if (midiManager) {
                                midiManager.playKeyboardNote(blackKey.pitch, 0, false);
                            }
                        }
                    }
                }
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
