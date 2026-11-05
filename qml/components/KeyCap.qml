import QtQuick
import DragShelf

// Small keyboard-shortcut chip, in the M3 "assist chip" spirit.
Rectangle {
    id: root

    property string label: ""

    implicitWidth: labelText.implicitWidth + M3.padSmall * 2
    implicitHeight: labelText.implicitHeight + M3.spaceExtraSmall * 2 - 2
    radius: M3.shapeSmall
    color: M3.surfaceRaisedHigh
    border.width: 1
    border.color: M3.outlineVariant

    StyledText {
        id: labelText

        anchors.centerIn: parent
        text: root.label
        font: M3.labelSmall
        color: M3.surfaceTextVariant
    }

    Behavior on color {
        ColorAnimation {
            duration: M3.durationDefaultEffects
            easing.type: Easing.BezierSpline
            easing.bezierCurve: M3.animDefaultEffects
        }
    }
}
