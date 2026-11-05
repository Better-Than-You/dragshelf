import QtQuick
import DragShelf

// Themed text primitive: plain text with M3 body defaults and a colour
// transition. Override `font`/`color` at the usage site.
Text {
    id: root

    renderType: Text.NativeRendering
    textFormat: Text.PlainText
    color: M3.surfaceText
    font: M3.bodyMedium

    Behavior on color {
        ColorAnimation {
            duration: M3.durationDefaultEffects
            easing.type: Easing.BezierSpline
            easing.bezierCurve: M3.animDefaultEffects
        }
    }
}
