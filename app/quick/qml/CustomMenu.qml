pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Controls.Material.impl

import PianoBooster

Menu {
    id: menu
    property bool exclusive: false
    topMargin: contentItem.Window?.window?.SafeArea?.margins.top ?? 0
    leftMargin: contentItem.Window?.window?.SafeArea?.margins.left ?? 0
    rightMargin: contentItem.Window?.window?.SafeArea?.margins.right ?? 0
    bottomMargin: contentItem.Window?.window?.SafeArea?.margins.bottom ?? 0
    implicitWidth: Math.max(
        implicitBackgroundWidth + leftInset + rightInset,
        ((menu.contentItem as ListView)?.contentItem?.visibleChildren ?? []).reduce((max, item) => Math.max(max, item?.implicitWidth ?? 0), 0) + leftPadding + rightPadding
    )
    delegate: MenuItem {
        id: menuItem
        autoExclusive: menu.exclusive || (menuItem.action?.ActionGroup?.group?.exclusive ?? false)
        indicator: menuItem.autoExclusive ? radioIndicator : checkIndicator
        RadioIndicator {
            id: radioIndicator
            x: menuItem.text ? (menuItem.mirrored ? menuItem.width - width - menuItem.rightPadding : menuItem.leftPadding) : menuItem.leftPadding + (menuItem.availableWidth - width) / 2
            y: menuItem.topPadding + (menuItem.availableHeight - height) / 2
            visible: menuItem.checkable && menuItem.autoExclusive
            control: menuItem
        }
        CheckIndicator {
            id: checkIndicator
            x: menuItem.text ? (menuItem.mirrored ? menuItem.width - width - menuItem.rightPadding : menuItem.leftPadding) : menuItem.leftPadding + (menuItem.availableWidth - width) / 2
            y: menuItem.topPadding + (menuItem.availableHeight - height) / 2
            visible: menuItem.checkable && !menuItem.autoExclusive
            control: menuItem
            checkState: menuItem.checked ? Qt.Checked : Qt.Unchecked
        }
    }
    Component.onCompleted: {
        if (contentItem.boundsMovement === undefined || contentItem.boundsBehavior === undefined) {
            return;
        }
        transformScale.origin.y = Qt.binding(() => contentItem.verticalOvershoot > 0 ? contentItem.height : 0);
        transformScale.yScale = Qt.binding(() => 1 + Math.log(Math.abs(contentItem.verticalOvershoot) + 1) * 0.01);
        contentItem.boundsMovement = Flickable.StopAtBounds;
        contentItem.boundsBehavior = Flickable.DragAndOvershootBounds;
        contentItem.transformOrigin = Qt.binding(() => contentItem.verticalOvershoot >= 0 ? Item.Top : Item.Bottom);
        contentItem.transform = transformScale;
    }
    property Scale transform: Scale {
        id: transformScale
    }
    onOpened: Conductor.performHapticFeedback()
}
