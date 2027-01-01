pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

CustomDialog {
    id: aboutDialog
    implicitWidth: 400
    focus: true
    title: qsTr("About %1").arg(Qt.application.name || AppInfo.name)
    standardButtons: Dialog.Ok
    contentItem: ScrollView {
        id: aboutScrollView
        contentWidth: availableWidth
        ColumnLayout {
            width: aboutScrollView.availableWidth
            Image {
                readonly property double size: 128
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: size
                Layout.preferredHeight: size
                source: "qrc:/pianobooster/resources/pianobooster-ng.svg"
                sourceSize.width: size
                sourceSize.height: size
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.fillWidth: true
                text: qsTr("Developed by %1").arg(Qt.application.organization || AppInfo.author)
                font.weight: Font.Light
                horizontalAlignment: Qt.AlignHCenter
                elide: Qt.ElideRight
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.fillWidth: true
                text: qsTr("App version")
                horizontalAlignment: Qt.AlignHCenter
                elide: Qt.ElideRight
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.fillWidth: true
                text: Qt.application.version || AppInfo.version
                font.weight: Font.Light
                horizontalAlignment: Qt.AlignHCenter
                elide: Qt.ElideRight
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                Layout.fillWidth: true
                text: AppInfo.description
                wrapMode: Text.WordWrap
                horizontalAlignment: Qt.AlignHCenter
            }
        }
    }
    footer: DialogButtonBox {
        Button {
            text: qsTr("Website")
            flat: true
            onClicked: Qt.openUrlExternally(AppInfo.url)
            DialogButtonBox.buttonRole: DialogButtonBox.HelpRole
        }
    }
}
