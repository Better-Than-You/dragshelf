import QtQuick
import DragShelf

// Material surface primitive: a Rectangle with theme-aware colour transitions
// and per-corner radius support (Qt 6.7+). Used for panels, chips and rows.
Rectangle {
    id: root

    color: "transparent"
    antialiasing: true

    Behavior on color {
        ColorAnimation {
            duration: M3.durationDefaultEffects
            easing.type: Easing.BezierSpline
            easing.bezierCurve: M3.animDefaultEffects
        }
    }

}
