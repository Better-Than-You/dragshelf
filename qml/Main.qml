import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Caelestia.FileSearch

ApplicationWindow {
    id: root

    // Fuzzel-matching palette (values from the user's fuzzel.ini [colors]).
    readonly property color cBg: "#dd030303"      // background=030303dd
    readonly property color cPanel: "#1ac6c6c6"   // input surface tint
    readonly property color cBorder: "#77c6c6c6"  // border=c6c6c677
    readonly property color cFocus: "#aac6c6c6"
    readonly property color cText: "#dde5e5e5"    // text=e5e5e5dd / input
    readonly property color cDim: "#ff767676"     // placeholder/counter
    readonly property color cHover: "#40c6c6c6"
    readonly property color cSelect: "#87c6c6c6"  // selection=c6c6c687
    // Inverted text for the selected row: dark ink on the light selection bar
    readonly property color cSelectText: "#f2030303"
    readonly property color cSelectDim: "#b4505050"

    // Dynamic caelestia variant — resolves M3 roles from the shell's
    // wallpaper-generated scheme (~/.local/state/caelestia/scheme.json) via
    // Theme.color(role, fallback), with these same hexes as fallbacks. Swap
    // the block above for this to re-enable:
    // readonly property color cBg: Theme.color("surfaceContainerLow", "#dd030303")
    // readonly property color cPanel: Theme.color("surfaceContainerHigh", "#1ac6c6c6")
    // readonly property color cFocus: Theme.color("primary", "#aac6c6c6")
    // readonly property color cBorder: Theme.color("outlineVariant", "#77c6c6c6")
    // readonly property color cText: Theme.color("onSurface", "#dde5e5e5")
    // readonly property color cDim: Theme.color("onSurfaceVariant", "#ff767676")
    // readonly property color cHover: Qt.alpha(Theme.color("onSurface", "#dde5e5e5"), 0.08)
    // readonly property color cSelect: Theme.color("secondaryContainer", "#87c6c6c6")
    // readonly property color cSelectText: Theme.color("onSecondaryContainer", "#f2030303")
    // readonly property color cSelectDim: Qt.alpha(Theme.color("onSecondaryContainer", "#f2030303"), 0.7)

    readonly property bool verbose: Qt.application.arguments.indexOf("--verbose") !== -1
    property bool dragActive: false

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

    // No quit-on-focus-loss, ever: with input.follow_mouse=1 the compositor
    // steals focus the instant the drag ghost leaves the window — quitting
    // here would kill Qt and cancel the DnD mid-flight before it reaches the
    // drop target. The palette closes on mouse release / drag finished after
    // a real drag (see delegate), or on Escape.

    Component.onCompleted: {
        dbg(Theme.shellAvailable
            ? "theme: shell scheme '" + Theme.sansFamily + "'/" + Theme.monoFamily
                + (Theme.transparencyEnabled ? " (transparency " + Theme.transparencyBase + ")" : "")
            : "theme: shell scheme not found, using built-in fallbacks")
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
        radius: 10
        color: root.cBg

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 10
            spacing: 8

            TextField {
                id: field
                Layout.fillWidth: true
                Layout.preferredHeight: 46
                font.family: "JetBrains Mono NF, monospace"
                font.pixelSize: 16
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
                    border.color: field.activeFocus ? root.cFocus : root.cBorder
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
                    required property string fileName
                    required property url fileUrl

                    width: ListView.view ? ListView.view.width : 0
                    height: 44
                    radius: 8
                    color: del.ListView.isCurrentItem ? root.cSelect
                        : ma.containsMouse ? root.cHover : "transparent"

                    // Inner layer that gets dragged: ListView owns the
                    // delegate's x/y, so moving/resetting the delegate itself
                    // slams it to the top of the content coordinates.
                    Item {
                        id: dragLayer
                        width: del.width
                        height: del.height

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 1

                            Label {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                text: del.fileName
                                color: del.ListView.isCurrentItem ? root.cSelectText : root.cText
                                font.family: "JetBrains Mono NF, monospace"
                                font.pixelSize: 13
                                elide: Text.ElideRight
                            }
                            Label {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignVCenter
                                text: del.display
                                color: del.ListView.isCurrentItem ? root.cSelectDim : root.cDim
                                font.family: "JetBrains Mono NF, monospace"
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

                            // Drag the dragLayer (not the delegate): it must
                            // carry the Drag attached properties itself for
                            // Drag.Automatic to start the native DnD session.
                            drag.target: dragLayer

                            onClicked: list.currentIndex = del.index
                            onDoubleClicked: root.activateIndex(del.index)
                            onReleased: {
                                dragLayer.x = 0
                                dragLayer.y = 0
                                // Release after a real drag ran its course:
                                // dismiss. (Normally onDragFinished below
                                // gets here first; this is the fallback.)
                                if (root.dragActive)
                                    Qt.quit()
                            }
                            onCanceled: {
                                // Grab was taken mid-press (native drag took
                                // over, or a flick started) — never quit here,
                                // the DnD may still be in flight.
                                dragLayer.x = 0
                                dragLayer.y = 0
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
                            Math.min(Math.max(ma.mouseX, 0), dragLayer.width),
                            Math.min(Math.max(ma.mouseY, 0), dragLayer.height))
                        Drag.mimeData: {
                            "text/uri-list": del.fileUrl.toString(),
                            "text/plain": del.fullPath
                        }
                        Drag.onDragStarted: {
                            // Keep the selection bar on the row being dragged.
                            list.currentIndex = del.index
                            // Automatic mode hides the source item (its render
                            // becomes the drag ghost) — keep the row in place.
                            dragLayer.visible = true
                            root.dragActive = true
                            dbg("started: " + del.fullPath)
                        }
                        Drag.onDragFinished: function(dropAction) {
                            dragLayer.visible = true
                            dragLayer.x = 0
                            dragLayer.y = 0
                            root.dragActive = false
                            dbg("finished action=" + dropAction)
                            // Don't trust the drop-action parameter (unreliable
                            // across Wayland targets): once a real drag ran,
                            // any ending means the user is done — dismiss.
                            Qt.quit()
                        }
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
