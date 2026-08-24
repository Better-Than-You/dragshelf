import QtQuick
import QtQuick.Controls.Basic

ApplicationWindow {
    id: root

    visible: true
    width: 780
    height: 560
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    title: "File Search"

    Rectangle {
        anchors.fill: parent
        radius: 12
        color: "#16161e"
        border.color: "#292e42"
        border.width: 1
    }
}
