pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

Page {
    id: scorePage
    title: Conductor.scoreTitle.length > 0 ? Conductor.scoreTitle : Qt.application.name

    property list<Action> actions: []
    property list<Action> extraActions: []
    readonly property alias scoreView: mainScoreView

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        ScoreView {
            id: mainScoreView
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        PianoKeyboard {
            Layout.fillWidth: true
            Layout.preferredHeight: implicitHeight
            visible: Settings.keyboardVisible
        }
    }
}
