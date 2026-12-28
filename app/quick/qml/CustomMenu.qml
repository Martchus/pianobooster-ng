pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material

Menu {
    id: control

    implicitWidth: Math.max(
        implicitBackgroundWidth + leftInset + rightInset,
        ((control.contentItem as ListView)?.contentItem?.visibleChildren ?? []).reduce((max, item) => Math.max(max, item?.implicitWidth ?? 0), 0) + leftPadding + rightPadding
    )
}
