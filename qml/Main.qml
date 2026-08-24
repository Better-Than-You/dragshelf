import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Caelestia.FileSearch

ApplicationWindow {
    id: root

    // Tokyo-Night-ish palette
    readonly property color cBg: "#16161e"
    readonly property color cPanel: "#1a1b26"
    readonly property color cBorder: "#292e42"
    readonly property color cText: "#c0caf5"
    readonly property color cDim: "#565f89"
    readonly property color cAccent: "#7aa2f7"
    readonly property color cHover: "#24283b"
    readonly property color cSelect: "#283457"

    property bool externalDrag: false
    property bool pressGuard: false
    property bool everActive: false
    readonly property bool verbose: Qt.application.arguments.indexOf("--verbose") !== -1

    function dbg(message) {
        if (verbose)
            console.log("[dnd]", message)
    }
    readonly property string footerDefault:
        "enter open · ctrl+alt+c copy path · ctrl+r rebuild · esc quit · drag rows into apps"

    function moveSelection(delta) {
        const n = list.count
        if (!n)
            return
        list.currentIndex = (((list.currentIndex + delta) % n) + n) % n
    }

    function activateIndex(i) {
        if (i < 0 || i >= list.count)
            return
        index.openAt(i)
        Qt.quit()
    }

    function activateCurrent() {
        activateIndex(list.currentIndex)
    }

    function flash(message) {
        footer.text = message
        flashTimer.restart()
    }

    width: 780
    height: 560
    visible: true
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    title: "File Search"

    // Launcher behavior: quit when the window loses focus, unless a native
    // drag out of the list is in flight (the compositor steals focus then),
    // or the user is mid-press and about to start one.
    onActiveChanged: {
        dbg("active=" + active + " externalDrag=" + externalDrag + " pressGuard=" + pressGuard)
        if (active)
            everActive = true
        else if (everActive && !externalDrag && !pressGuard)
            Qt.quit()
    }

    Component.onCompleted: {
        index.start()
        field.forceActiveFocus()
    }

    FileIndexModel {
        id: index
        onErrorOccurred: (message) => root.flash("error: " + message)
        onNotice: (message) => root.flash(message)
    }

    Shortcut {
        sequence: "Escape"
        enabled: !root.externalDrag
        onActivated: Qt.quit()
    }
    Shortcut {
        sequence: "Ctrl+Alt+C"
        onActivated: index.copyPathToClipboard(list.currentIndex)
    }
    Shortcut {
        sequence: "Ctrl+R"
        onActivated: index.refresh()
    }

    Rectangle {
        id: panel
        anchors.fill: parent
        radius: 12
        color: root.cBg
        border.color: root.cBorder
        border.width: 1

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 8

            TextField {
                id: field
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                font.family: "monospace"
                font.pixelSize: 15
                color: root.cText
                placeholderText: "Search files…"
                placeholderTextColor: root.cDim
                selectByMouse: true
                verticalAlignment: TextInput.AlignVCenter
                leftPadding: 14
                rightPadding: 14
                background: Rectangle {
                    radius: 8
                    color: root.cPanel
                    border.color: field.activeFocus ? root.cAccent : root.cBorder
                    border.width: 1
                }
                onTextChanged: searchDelay.restart()
                Keys.onUpPressed: root.moveSelection(-1)
                Keys.onDownPressed: root.moveSelection(1)
                onAccepted: root.activateCurrent()
            }

            Timer {
                id: searchDelay
                interval: 110
                onTriggered: index.setFilter(field.text)
            }

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: stats.implicitHeight

                Label {
                    id: stats
                    anchors.left: parent.left
                    color: root.cDim
                    font.pixelSize: 11
                    text: index.rebuilding ? "Indexing…"
                        : !index.ready ? "Loading cache…"
                        : Number(index.filteredCount).toLocaleString() + " shown · "
                          + Number(index.totalCount).toLocaleString() + " indexed"
                }

                BusyIndicator {
                    anchors.right: parent.right
                    anchors.verticalCenter: stats.verticalCenter
                    width: 16
                    height: 16
                    running: index.rebuilding
                    visible: running
                }
            }

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: index
                spacing: 2
                boundsBehavior: Flickable.StopAtBounds
                currentIndex: -1
                highlightMoveDuration: 50
                highlightResizeDuration: 0
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                    width: 6
                    background: null
                    contentItem: Rectangle {
                        implicitWidth: 6
                        radius: 3
                        color: root.cBorder
                    }
                }

                onCountChanged: currentIndex = count ? Math.min(Math.max(currentIndex, 0), count - 1) : -1

                highlight: Rectangle {
                    radius: 8
                    color: root.cSelect
                }

                delegate: Rectangle {
                    id: del

                    required property int index
                    required property string display
                    required property string fullPath
                    required property url fileUrl

                    width: ListView.view ? ListView.view.width : 0
                    height: 44
                    radius: 8
                    color: del.ListView.isCurrentItem ? root.cSelect
                        : ma.containsMouse ? root.cHover : "transparent"

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 1

                        Label {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            text: del.display
                            color: del.ListView.isCurrentItem ? root.cAccent : root.cText
                            font.family: "monospace"
                            font.pixelSize: 13
                            elide: Text.ElideMiddle
                        }
                        Label {
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignVCenter
                            text: del.fullPath
                            color: root.cDim
                            font.family: "monospace"
                            font.pixelSize: 11
                            elide: Text.ElideMiddle
                        }
                    }

                    MouseArea {
                        id: ma
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.LeftButton
                        cursorShape: Qt.ArrowCursor

                        // Drag the delegate itself: Drag.Automatic only starts
                        // the native Wayland DnD session when the item being
                        // dragged carries the Drag attached properties.
                        drag.target: del

                        onPressed: root.pressGuard = true
                        onClicked: list.currentIndex = del.index
                        onDoubleClicked: root.activateIndex(del.index)
                        onReleased: {
                            del.x = 0
                            del.y = 0
                            root.pressGuard = false
                        }
                        onCanceled: {
                            del.x = 0
                            del.y = 0
                            root.pressGuard = false
                        }
                    }

                    // Native drag-and-drop: Automatic mode starts the system
                    // DnD session once movement passes the platform threshold,
                    // offering file:/// plus a plain-text path fallback so
                    // browsers/Dolphin accept files and terminals get a path.
                    Drag.active: ma.drag.active
                    Drag.supportedActions: Qt.CopyAction
                    Drag.proposedAction: Qt.CopyAction
                    Drag.dragType: Drag.Automatic
                    Drag.hotSpot: Qt.point(
                        Math.min(Math.max(ma.mouseX, 0), del.width),
                        Math.min(Math.max(ma.mouseY, 0), del.height))
                    Drag.mimeData: {
                        "text/uri-list": del.fileUrl.toString(),
                        "text/plain": del.fullPath
                    }
                    Drag.onDragStarted: {
                        dbg("started: " + del.fullPath)
                        root.externalDrag = true
                        root.pressGuard = false
                    }
                    Drag.onDragFinished: {
                        dbg("finished")
                        root.externalDrag = false
                        del.x = 0
                        del.y = 0
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: list.count === 0
                    color: root.cDim
                    font.pixelSize: 13
                    text: index.rebuilding ? "Building index…"
                        : !index.ready ? "Loading cache…"
                        : field.text.length ? "No matches" : "No files indexed"
                }
            }

            Label {
                id: footer
                Layout.alignment: Qt.AlignHCenter
                color: root.cDim
                font.pixelSize: 11
                text: root.footerDefault
            }
        }
    }

    Timer {
        id: flashTimer
        interval: 1800
        onTriggered: footer.text = root.footerDefault
    }
}
