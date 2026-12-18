import QtQuick
import DragShelf

// Shortcut hint: one small key cap per key (icon glyph where the key has a
// symbol, plain text otherwise) followed by what the shortcut does.
Item {
    id: root

    // e.g. ["shift", "enter"]; names with a key glyph render as icons.
    property var keys: []
    property string label: ""

    readonly property var keyIcons: ({
        "enter": "key_enter",
        "shift": "key_shift"
    })

    implicitWidth: content.implicitWidth
    implicitHeight: 22

    Row {
        id: content

        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        Row {
            spacing: 2
            anchors.verticalCenter: parent.verticalCenter

            Repeater {
                model: root.keys

                Rectangle {
                    id: cap

                    required property string modelData
                    readonly property string glyph: root.keyIcons[modelData] || ""

                    width: Math.max(height, capContent.implicitWidth + (glyph !== "" ? 4 : 10))
                    height: 20
                    radius: 6
                    color: M3.surfaceContainerHighest
                    border.width: 1
                    border.color: M3.outlineVariant

                    MaterialIcon {
                        id: capIcon

                        anchors.centerIn: parent
                        visible: cap.glyph !== ""
                        icon: cap.glyph
                        font: M3.iconSmall
                        color: M3.surfaceText
                    }

                    StyledText {
                        id: capText

                        anchors.centerIn: parent
                        visible: cap.glyph === ""
                        text: cap.modelData
                        font: M3.labelSmall
                        color: M3.surfaceText
                    }

                    Item {
                        id: capContent
                        visible: false
                        implicitWidth: cap.glyph !== "" ? capIcon.implicitWidth : capText.implicitWidth
                    }
                }
            }
        }

        StyledText {
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            font: M3.labelSmall
            color: M3.surfaceTextVariant
        }
    }
}
