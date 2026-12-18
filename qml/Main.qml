import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import DragShelf

// DragShelf palette — Material 3 redesign.
//
// The native drag-and-drop contract is unchanged: the item that starts the
// drag carries the Drag.* attached properties itself (never the ListView
// delegate, whose x/y the view owns), and it is kept visible while the
// automatic DnD session uses its render as the ghost.
ApplicationWindow {
    id: root

    // Set while a native drag session is in flight, so the mouse-release
    // fallback knows to dismiss the palette.
    property bool dragActive: false

    readonly property bool verbose: Qt.application.arguments.indexOf("--verbose") !== -1

    // Prefix filter state. The hidden token (":/", ":i", …) is kept separate
    // from the field text so the query stays clean while the chip marks the
    // active category. `prefixWaiting` is the ":"-typed state before a valid
    // category prefix arrives.
    property bool prefixWaiting: false
    property string activeCategory: ""
    property string activePrefixToken: ""
    readonly property bool prefixActive: activeCategory.length > 0

    function dbg(message) {
        if (verbose)
            console.log("[dnd]", message);
    }

    function moveSelection(delta) {
        const n = list.count;
        if (!n)
            return;
        list.currentIndex = (((list.currentIndex + delta) % n) + n) % n;
        list.positionViewAtIndex(list.currentIndex, ListView.Contain);
    }

    function activateIndex(i) {
        if (i < 0 || i >= list.count)
            return;
        index.openAt(i);
        Qt.quit();
    }

    function activateCurrent() {
        activateIndex(list.currentIndex);
    }

    function flash(message) {
        footer.text = message;
        flashTimer.restart();
    }

    function resetPrefixState() {
        prefixWaiting = false;
        activeCategory = "";
        activePrefixToken = "";
    }

    // The model still receives a complete ":/query" string even though the
    // field only shows "query" once the chip is active.
    function currentFilterText() {
        return prefixActive ? activePrefixToken + field.text : field.text;
    }

    function applyFilterText() {
        index.setFilter(currentFilterText());
    }

    function categoryLabel(category) {
        switch (category) {
        case "folder": return "Folders";
        case "images": return "Images";
        case "videos": return "Videos";
        case "documents": return "Documents";
        case "files": return "Files";
        default:
            return category.length
                ? category.charAt(0).toUpperCase() + category.slice(1)
                : "";
        }
    }

    function categoryIcon(category) {
        switch (category) {
        case "folder": return "folder";
        case "images": return "image";
        case "videos": return "movie";
        case "documents": return "description";
        case "files": return "insert_drive_file";
        default: return "search";
        }
    }

    function handleTextChanged() {
        if (prefixActive) {
            // Only the query lives in the field while a filter is active.
            searchDelay.restart();
            return;
        }

        const state = index.prefixState(field.text);

        // Unknown prefix (e.g. ":x"): drop the whole thing and go back to a
        // normal search instead of showing no results.
        if (state === "invalid") {
            const invalid = field.text;
            resetPrefixState();
            field.text = "";
            root.flash("Unknown filter prefix: " + invalid);
            searchDelay.restart();
            return;
        }

        if (state === "active") {
            // Promote ":/" into the chip and leave only the query in the
            // field. Assigning text re-enters this handler in active mode.
            activePrefixToken = index.prefixToken(field.text);
            activeCategory = index.prefixCategory(field.text);
            prefixWaiting = false;
            field.text = index.prefixQuery(field.text);
            searchDelay.restart();
            return;
        }

        prefixWaiting = state === "waiting";
        searchDelay.restart();
    }

    // Escape leaves the prefix filter first (keeping the typed query) and only
    // quits when no filter is active.
    function exitPrefixFilter() {
        if (prefixActive) {
            resetPrefixState();
            field.forceActiveFocus();
            applyFilterText();
            return true;
        }
        if (prefixWaiting) {
            resetPrefixState();
            field.text = "";
            field.forceActiveFocus();
            applyFilterText();
            return true;
        }
        return false;
    }

    // Backspace on an empty filtered query closes the filter entirely and
    // returns to the unfiltered list, so the chip cannot get stuck on screen.
    function closePrefixFilter() {
        resetPrefixState();
        field.text = "";
        field.forceActiveFocus();
        applyFilterText();
    }

    // Reveal the row's location in the file manager, then dismiss the palette
    // (it is always-on-top, so it would otherwise cover the file manager).
    function revealIndex(i) {
        if (i < 0 || i >= list.count)
            return;
        index.openContainingFolderAt(i);
        Qt.quit();
    }

    function revealCurrent() {
        revealIndex(list.currentIndex);
    }

    width: 780
    height: 560
    visible: true
    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.Tool
    title: "DragShelf"

    Component.onCompleted: {
        dbg("theme: source " + Theme.source);
        dbg(M3.surfaceOpacity < 1
            ? "theme: surface opacity " + M3.surfaceOpacity.toFixed(2)
            : "theme: surfaces opaque");
        index.start();
        field.forceActiveFocus();
    }

    FileIndexModel {
        id: index
        onErrorOccurred: (message) => root.flash("error: " + message)
        onNotice: (message) => root.flash(message)
    }

    Shortcut {
        sequence: "Escape"
        onActivated: {
            if (!root.exitPrefixFilter())
                Qt.quit();
        }
    }
    Shortcut {
        // Shift+Enter reveals the selected entry's location in the file
        // manager instead of opening the file itself. Backspace is handled by
        // the field itself (see SearchField usage): a focused TextField
        // consumes ShortcutOverride for Backspace.
        sequences: ["Shift+Return", "Shift+Enter"]
        onActivated: root.revealCurrent()
    }
    Shortcut {
        sequence: "Ctrl+Alt+C"
        onActivated: index.copyPathToClipboard(list.currentIndex)
    }
    Shortcut {
        sequence: "Ctrl+R"
        onActivated: index.refresh()
    }

    // --- Palette surface ----------------------------------------------------
    StyledRect {
        id: panel

        anchors.fill: parent
        radius: M3.shapeExtraLarge
        color: M3.surfaceRaised
        border.width: 1
        border.color: M3.outlineVariant

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: M3.padLarge
            spacing: M3.spaceMedium

            // --- Search field ---
            SearchField {
                id: field

                Layout.fillWidth: true
                filterLabel: root.prefixActive ? root.categoryLabel(root.activeCategory) : ""
                filterIcon: root.prefixActive ? root.categoryIcon(root.activeCategory) : ""
                placeholderText: root.prefixActive
                    ? "Search " + root.categoryLabel(root.activeCategory).toLowerCase() + "…"
                    : "Search files…"
                onTextChanged: root.handleTextChanged()
                onAccepted: root.activateCurrent()

                // Field-level handling, not a window Shortcut: a focused
                // TextField accepts ShortcutOverride for Backspace, so a
                // `Shortcut { sequence: "Backspace" }` never activates here.
                Keys.onPressed: (event) => {
                    if (event.key === Qt.Key_Backspace && root.prefixActive
                        && field.text.length === 0) {
                        root.closePrefixFilter();
                        event.accepted = true;
                        return;
                    }
                }
                Keys.onUpPressed: (event) => {
                    root.moveSelection(-1);
                    event.accepted = true;
                }
                Keys.onDownPressed: (event) => {
                    root.moveSelection(1);
                    event.accepted = true;
                }
            }

            // One frame: filtering is async and cancels stale runs itself, so
            // this only coalesces key-repeat/paste bursts.
            Timer {
                id: searchDelay

                interval: 16
                onTriggered: root.applyFilterText()
            }

            // --- Status row ---
            RowLayout {
                Layout.fillWidth: true
                spacing: M3.spaceSmall

                StyledText {
                    id: stats

                    Layout.fillWidth: true
                    font: M3.labelSmall
                    color: M3.surfaceTextVariant
                    text: {
                        if (root.prefixWaiting)
                            return "Choose a filter — " + index.prefixHints();
                        if (index.rebuilding)
                            return "Indexing…";
                        if (!index.ready)
                            return "Loading cache…";
                        const counts = Number(index.filteredCount).toLocaleString() + " shown · "
                            + Number(index.totalCount).toLocaleString() + " indexed";
                        return root.prefixActive
                            ? root.categoryLabel(root.activeCategory) + " · " + counts
                            : counts;
                    }
                }

                BusyIndicator {
                    Layout.preferredWidth: 18
                    Layout.preferredHeight: 18
                    running: index.rebuilding
                    visible: running
                }
            }

            // --- File list ---
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ListView {
                    id: list

                    anchors.fill: parent
                    clip: true
                    model: index
                    spacing: M3.spaceExtraSmall
                    boundsBehavior: Flickable.StopAtBounds
                    currentIndex: -1

                    onCountChanged: currentIndex = count ? Math.min(Math.max(currentIndex, 0), count - 1) : -1

                    ScrollBar.vertical: ScrollBar {
                        policy: ScrollBar.AsNeeded
                        width: 6
                        background: Item {}
                        contentItem: Rectangle {
                            implicitWidth: 6
                            radius: 3
                            color: M3.outline
                        }
                    }

                    delegate: Item {
                        id: del

                        required property int index
                        required property string display
                        required property string fullPath
                        required property string fileName
                        required property url fileUrl
                        required property bool isDir

                        width: ListView.view ? ListView.view.width : 0
                        height: 56

                        // Row background follows hover / keyboard selection.
                        StyledRect {
                            anchors.fill: parent
                            radius: M3.shapeMedium
                            color: del.ListView.isCurrentItem ? M3.secondaryContainer
                                : ma.containsMouse ? M3.surfaceRaisedHigh
                                : "transparent"
                        }

                        // Inner layer that gets dragged: ListView owns the
                        // delegate's x/y, so moving/resetting the delegate
                        // itself slams it to the top of the content
                        // coordinates. No anchors here on purpose — the drag
                        // target must be free to move.
                        Item {
                            id: dragLayer

                            width: del.width
                            height: del.height

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: M3.padMedium
                                // Reserve room for the reveal button on the right.
                                anchors.rightMargin: M3.padSmall + 36 + M3.spaceSmall
                                spacing: M3.spaceMedium

                                MaterialIcon {
                                    Layout.alignment: Qt.AlignVCenter
                                    Layout.preferredWidth: 24
                                    icon: {
                                        if (del.isDir)
                                            return "folder";
                                        const name = del.fileName;
                                        if (!name || name.indexOf('.') === -1)
                                            return "insert_drive_file";
                                        const lower = name.toLowerCase();
                                        if (lower.endsWith(".txt") || lower.endsWith(".log") || lower.endsWith(".rtf"))
                                            return "description";
                                        if (lower.endsWith(".md") || lower.endsWith(".markdown"))
                                            return "markdown";
                                        if (lower.endsWith(".csv") || lower.endsWith(".xlsx") || lower.endsWith(".xls"))
                                            return "table_chart";
                                        if (lower.endsWith(".pdf"))
                                            return "pdf";
                                        if (lower.endsWith(".py") || lower.endsWith(".js") || lower.endsWith(".ts") || lower.endsWith(".jsx") || lower.endsWith(".tsx") || lower.endsWith(".cpp") || lower.endsWith(".c") || lower.endsWith(".h") || lower.endsWith(".hpp") || lower.endsWith(".rs") || lower.endsWith(".go") || lower.endsWith(".java") || lower.endsWith(".json") || lower.endsWith(".xml") || lower.endsWith(".yaml") || lower.endsWith(".yml") || lower.endsWith(".toml") || lower.endsWith(".qml") || lower.endsWith(".html") || lower.endsWith(".css") || lower.endsWith(".scss") || lower.endsWith(".lua") || lower.endsWith(".php") || lower.endsWith(".rb") || lower.endsWith(".sql") || lower.endsWith(".vue") || lower.endsWith(".svelte"))
                                            return "code";
                                        if (lower.endsWith(".sh") || lower.endsWith(".bash") || lower.endsWith(".zsh") || lower.endsWith(".fish") || lower.endsWith(".bat") || lower.endsWith(".cmd") || lower.endsWith(".ps1"))
                                            return "terminal";
                                        if (lower.endsWith(".zip") || lower.endsWith(".tar") || lower.endsWith(".gz") || lower.endsWith(".7z") || lower.endsWith(".xz") || lower.endsWith(".bz2") || lower.endsWith(".rar"))
                                            return "folder_zip";
                                        if (lower.endsWith(".png") || lower.endsWith(".jpg") || lower.endsWith(".jpeg") || lower.endsWith(".gif") || lower.endsWith(".webp") || lower.endsWith(".svg") || lower.endsWith(".ico") || lower.endsWith(".avif") || lower.endsWith(".heic") || lower.endsWith(".bmp"))
                                            return "image";
                                        if (lower.endsWith(".mp4") || lower.endsWith(".mkv") || lower.endsWith(".mov") || lower.endsWith(".webm") || lower.endsWith(".avi") || lower.endsWith(".flv"))
                                            return "movie";
                                        if (lower.endsWith(".mp3") || lower.endsWith(".wav") || lower.endsWith(".flac") || lower.endsWith(".ogg") || lower.endsWith(".m4a") || lower.endsWith(".opus"))
                                            return "music_note";
                                        if (lower.endsWith(".csv") || lower.endsWith(".xls") || lower.endsWith(".xlsx"))
                                            return "table_chart";
                                        return "insert_drive_file";
                                    }
                                    font: M3.iconMedium
                                    color: del.ListView.isCurrentItem
                                        ? M3.secondaryContainerText
                                        : M3.surfaceTextVariant
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 2

                                    Text {
                                        Layout.fillWidth: true
                                        text: del.fileName
                                        font: M3.bodyLarge
                                        color: del.ListView.isCurrentItem
                                            ? M3.secondaryContainerText
                                            : M3.surfaceText
                                        elide: Text.ElideRight
                                        renderType: Text.NativeRendering
                                    }

                                    Text {
                                        Layout.fillWidth: true
                                        text: del.display
                                        font: M3.labelSmall
                                        color: del.ListView.isCurrentItem
                                            ? Qt.alpha(M3.secondaryContainerText, 0.75)
                                            : M3.surfaceTextVariant
                                        elide: Text.ElideMiddle
                                        renderType: Text.NativeRendering
                                    }
                                }
                            }

                            MouseArea {
                                id: ma

                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton
                                cursorShape: Qt.ArrowCursor

                                // Drag the dragLayer (not the delegate): it
                                // must carry the Drag attached properties
                                // itself for Drag.Automatic to start the
                                // native DnD session.
                                drag.target: dragLayer

                                onClicked: list.currentIndex = del.index
                                onDoubleClicked: root.activateIndex(del.index)
                                onReleased: {
                                    dragLayer.x = 0;
                                    dragLayer.y = 0;
                                    // Release after a real drag ran its
                                    // course: dismiss. (Normally
                                    // onDragFinished gets here first; this is
                                    // the fallback.)
                                    if (root.dragActive)
                                        Qt.quit();
                                }
                                onCanceled: {
                                    // Grab was taken mid-press (native drag
                                    // took over, or a flick started) — never
                                    // quit here, the DnD may still be in
                                    // flight.
                                    dragLayer.x = 0;
                                    dragLayer.y = 0;
                                }
                            }

                            // Reveal-in-file-manager action. Declared after the
                            // drag MouseArea so it sits above it (later
                            // siblings are raised) and takes clicks without
                            // starting a drag.
                            Item {
                                id: revealButton

                                z: 2
                                width: 36
                                height: 36
                                anchors.right: parent.right
                                anchors.rightMargin: M3.padSmall
                                anchors.verticalCenter: parent.verticalCenter

                                Accessible.role: Accessible.Button
                                Accessible.name: "Open containing folder"

                                Rectangle {
                                    anchors.fill: parent
                                    radius: M3.shapeFull
                                    color: del.ListView.isCurrentItem
                                        ? M3.secondaryContainerText
                                        : M3.surfaceText
                                    opacity: revealMouse.containsMouse ? 0.10 : 0.0

                                    Behavior on opacity {
                                        NumberAnimation {
                                            duration: M3.durationFastEffects
                                            easing.type: Easing.BezierSpline
                                            easing.bezierCurve: M3.animDefaultEffects
                                        }
                                    }
                                }

                                MaterialIcon {
                                    anchors.centerIn: parent
                                    icon: "folder_open"
                                    font: M3.iconSmall
                                    color: del.ListView.isCurrentItem
                                        ? M3.secondaryContainerText
                                        : M3.surfaceTextVariant
                                }

                                MouseArea {
                                    id: revealMouse

                                    anchors.fill: parent
                                    hoverEnabled: true
                                    acceptedButtons: Qt.LeftButton
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: root.revealIndex(del.index)
                                }

                                ToolTip.visible: revealMouse.containsMouse
                                ToolTip.delay: 500
                                ToolTip.text: "Open location (Shift+Enter)"
                            }

                            // Native drag-and-drop: Automatic mode starts the
                            // system DnD session once movement passes the
                            // platform threshold, offering file:/// plus a
                            // plain-text path fallback so browsers/Dolphin
                            // accept files and terminals get a path.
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
                                // Keep the selection bar on the row being
                                // dragged.
                                list.currentIndex = del.index;
                                // Automatic mode hides the source item (its
                                // render becomes the drag ghost) — keep the
                                // row in place.
                                dragLayer.visible = true;
                                root.dragActive = true;
                                dbg("started: " + del.fullPath);
                            }
                            Drag.onDragFinished: function(dropAction) {
                                dragLayer.visible = true;
                                dragLayer.x = 0;
                                dragLayer.y = 0;
                                root.dragActive = false;
                                dbg("finished action=" + dropAction);
                                // Don't trust the drop-action parameter
                                // (unreliable across Wayland targets): once a
                                // real drag ran, any ending means the user is
                                // done — dismiss.
                                Qt.quit();
                            }
                        }
                    }
                }

                StyledText {
                    anchors.centerIn: parent
                    horizontalAlignment: Text.AlignHCenter
                    visible: list.count === 0
                    color: M3.surfaceTextVariant
                    font: M3.labelMedium
                    text: {
                        if (index.rebuilding)
                            return "Building index…";
                        if (!index.ready)
                            return "Loading cache…";
                        if (root.prefixWaiting)
                            return "No files indexed";
                        if (root.prefixActive) {
                            return "No matching "
                                + root.categoryLabel(root.activeCategory).toLowerCase();
                        }
                        return field.text.length ? "No matches" : "No files indexed";
                    }
                }
            }

            // --- Shortcut hints ---
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: M3.spaceSmall

                KeyCap { label: "↵ open" }
                KeyCap { label: "shift+↵ location" }
                KeyCap { label: "ctrl+alt+c copy" }
                KeyCap { label: "ctrl+r rebuild" }
                KeyCap { label: ": filter" }
                KeyCap {
                    label: root.prefixActive || root.prefixWaiting
                        ? "esc clear filter"
                        : "esc quit"
                }
            }

            // Transient feedback (errors, notices, "path copied").
            StyledText {
                id: footer

                Layout.fillWidth: true
                Layout.preferredHeight: visible ? implicitHeight : 0
                horizontalAlignment: Text.AlignHCenter
                visible: text.length > 0
                font: M3.labelSmall
                color: M3.surfaceTextVariant
                text: ""
            }
        }
    }

    Timer {
        id: flashTimer

        interval: 2200
        onTriggered: footer.text = ""
    }
}
