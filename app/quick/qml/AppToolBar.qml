pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

import PianoBooster

ToolBar {
    id: appToolBar
    Material.background: Material.primary

    required property AppDrawer drawer
    required property StackView pageStack

    readonly property bool isRootPage: pageStack.depth <= 1
    readonly property var currentPage: pageStack.currentItem
    readonly property var currentActions: currentPage?.actions ?? []
    readonly property var currentExtraActions: currentPage?.extraActions ?? []

    RowLayout {
        anchors.fill: parent
        spacing: 4

        // Menu or Back button
        ToolButton {
            visible: appToolBar.isRootPage
            icon.name: "hamburger-menu-symbolic"
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Menu")
            onClicked: appToolBar.drawer.open()
        }

        ToolButton {
            visible: !appToolBar.isRootPage
            icon.name: "go-previous-symbolic"
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Back")
            onClicked: appToolBar.pageStack.pop()
        }

        // Title
        Label {
            text: appToolBar.isRootPage
                  ? (Conductor.scoreTitle.length > 0 ? Conductor.scoreTitle : Qt.application.name)
                  : (appToolBar.currentPage?.title ?? "")
            elide: Label.ElideRight
            font.bold: true
            verticalAlignment: Qt.AlignVCenter
            Layout.fillWidth: true
        }

        // Playback buttons: only shown on the root page
        RowLayout {
            visible: appToolBar.isRootPage
            spacing: 2

            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "zoom-out-symbolic"
                text: qsTr("Zoom Out")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore
                onClicked: appToolBar.drawer.scoreView?.zoomOut()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "zoom-in-symbolic"
                text: qsTr("Zoom In")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: Conductor.hasScore
                onClicked: appToolBar.drawer.scoreView?.zoomIn()
            }
            ToolButton {
                display: AbstractButton.IconOnly
                icon.name: "view-zoom-fit-width-symbolic"
                text: qsTr("Fit Width")
                ToolTip.visible: hovered
                ToolTip.text: text
                enabled: appToolBar.drawer.scoreView?.canZoomToPageWidth ?? false
                onClicked: appToolBar.drawer.scoreView?.zoomToPageWidth()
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

        // Nested page actions (if any)
        Repeater {
            model: appToolBar.currentActions
            ToolButton {
                required property Action modelData
                action: modelData
                display: AbstractButton.IconOnly
                ToolTip.visible: hovered
                ToolTip.text: text
            }
        }

        // Extra actions overflow button (if any)
        ToolButton {
            id: extraActionsButton
            visible: appToolBar.currentExtraActions.length > 0
            icon.name: "view-more-symbolic"
            text: qsTr("More")
            ToolTip.visible: hovered
            ToolTip.text: text
            onClicked: extraActionsMenu.open()

            CustomMenu {
                id: extraActionsMenu
                Instantiator {
                    model: appToolBar.currentExtraActions
                    delegate: Action {
                        required property Action modelData
                        text: modelData.text
                        icon.name: modelData.icon.name
                        enabled: modelData.enabled
                        checkable: modelData.checkable
                        checked: modelData.checked
                        onTriggered: modelData.trigger()
                    }
                    onObjectAdded: (index, object) => extraActionsMenu.insertAction(index, object)
                    onObjectRemoved: (index, object) => extraActionsMenu.removeAction(object)
                }
            }
        }
    }
}
