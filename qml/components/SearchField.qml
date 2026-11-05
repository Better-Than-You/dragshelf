import QtQuick
import QtQuick.Controls.Basic
import DragShelf

// Material 3 filled search field: pill-shaped, tonal container, leading icon
// and a state-aware border. Exposes the normal TextField API (text, focus,
// accepted, ...).
//
// When a category prefix filter is active the typed ":/"-style token is hidden
// from the text; instead `filterLabel`/`filterIcon` render a small chip at the
// start of the field so the active filter stays visible without polluting the
// query.
TextField {
    id: root

    property string filterLabel: ""
    property string filterIcon: ""
    readonly property bool filterActive: filterLabel.length > 0

    implicitHeight: 52
    leftPadding: M3.padLarge
        + (root.filterActive ? filterChip.implicitWidth : icon.implicitWidth)
        + M3.padSmall
    rightPadding: M3.padLarge
    topPadding: 0
    bottomPadding: 0

    verticalAlignment: TextInput.AlignVCenter
    horizontalAlignment: TextInput.AlignLeft

    color: M3.surfaceText
    placeholderTextColor: M3.surfaceTextVariant
    selectionColor: Qt.alpha(M3.primary, 0.35)
    selectedTextColor: M3.surfaceText
    font: M3.bodyLarge
    renderType: TextInput.NativeRendering

    background: StyledRect {
        radius: M3.shapeFull
        color: root.activeFocus ? M3.surfaceRaisedHighest : M3.surfaceRaisedHigh
        border.width: root.activeFocus ? 2 : 1
        border.color: root.activeFocus ? M3.primary : M3.outline
    }

    MaterialIcon {
        id: icon

        icon: "search"
        font: M3.iconMedium
        color: root.activeFocus ? M3.primary : M3.surfaceTextVariant
        visible: !root.filterActive
        anchors.left: parent.left
        anchors.leftMargin: M3.padLarge
        anchors.verticalCenter: parent.verticalCenter
    }

    // Active-filter indicator: replaces the search glyph with the category
    // icon plus its name. The category prefix itself never appears as text.
    StyledRect {
        id: filterChip

        visible: root.filterActive
        anchors.left: parent.left
        anchors.leftMargin: M3.padLarge
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: chipRow.implicitWidth + M3.padSmall * 2
        implicitHeight: chipRow.implicitHeight + M3.spaceExtraSmall
        radius: M3.shapeFull
        color: Qt.alpha(M3.primary, 0.14)
        border.width: 1
        border.color: Qt.alpha(M3.primary, 0.35)

        Row {
            id: chipRow

            anchors.centerIn: parent
            spacing: M3.spaceExtraSmall

            MaterialIcon {
                anchors.verticalCenter: parent.verticalCenter
                icon: root.filterIcon
                font: M3.iconSmall
                color: M3.primary
            }

            StyledText {
                anchors.verticalCenter: parent.verticalCenter
                text: root.filterLabel
                font: M3.labelMedium
                color: M3.primary
            }
        }
    }
}
