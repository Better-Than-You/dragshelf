import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import DragShelf

// DragShelf palette — Material 3 redesign.
//
// The native drag-and-drop contract is unchanged: the item that starts the
// drag carries the Drag.* attached properties itself (never the ListView
// delegate, whose x/y the view owns). Qt sends no drag icon unless
// Drag.imageSource is set, so each press grabs the off-screen `ghost` chip
// into it before the drag threshold is reached.
ApplicationWindow {
    id: root

    // Set while a native drag session is in flight, so the mouse-release
    // fallback knows to dismiss the palette.
    property bool dragActive: false

    // Drag ghost: what the off-screen chip shows, and the live grab result
    // (kept referenced so its image:// URL stays valid during the drag).
    property string ghostName: ""
    property string ghostKind: ""
    property var ghostGrab: null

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
        const step = 56 + list.spacing;
        const top = list.currentIndex * step;
        let target = list.contentY;
        if (top < target)
            target = top;
        else if (top + 56 > target + list.height)
            target = top + 56 - list.height;
        target = Math.max(0, Math.min(target, list.contentHeight - list.height));
        scrollAnim.stop();
        scrollAnim.to = target;
        scrollAnim.start();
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
        index.highlightColor = M3.primary.toString();
        dbg("theme: source " + Theme.source);
        dbg("theme: frame " + (Theme.compositorFrame ? "compositor" : "own")
            + " radius " + Theme.frameRadius);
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
        // On niri the compositor clips the window and draws the ring; match
        // its radius and leave the outline to it (Theme.compositorFrame).
        radius: Theme.frameRadius
        color: M3.surfaceRaised
        border.width: Theme.compositorFrame ? 0 : 1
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

                    NumberAnimation {
                        id: scrollAnim
                        target: list
                        property: "contentY"
                        duration: M3.durationFastEffects
                        easing.type: Easing.OutCubic
                    }

                    // One selection pill that slides to the current row
                    // (ease-out) instead of each row fading in/out.
                    highlightFollowsCurrentItem: false
                    highlight: Rectangle {
                        width: list.width
                        height: 56
                        radius: M3.shapeMedium
                        color: M3.selectionFill
                        visible: list.currentItem !== null
                        y: Math.max(0, list.currentIndex) * (56 + list.spacing)

                        Behavior on y {
                            NumberAnimation {
                                duration: M3.durationFastEffects
                                easing.type: Easing.OutCubic
                            }
                        }
                    }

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
                        required property string parentPath
                        required property string kind
                        required property string age
                        required property string sizeText
                        required property string nameMarkup
                        required property string fullPath
                        required property string fileName
                        required property url fileUrl
                        required property bool isDir
                        readonly property bool dragging: root.dragActive && del.ListView.isCurrentItem

                        width: ListView.view ? ListView.view.width : 0
                        height: 56

                        // Row background follows hover / keyboard selection.
                        StyledRect {
                            anchors.fill: parent
                            radius: M3.shapeMedium
                            color: del.ListView.isCurrentItem ? "transparent"
                                : ma.containsMouse ? M3.surfaceRaisedHigh
                                : "transparent"
                            border.width: del.dragging ? 2 : 0
                            border.color: M3.primary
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
                            opacity: del.dragging ? 0.4 : 1

                            Behavior on opacity {
                                NumberAnimation {
                                    duration: M3.durationFastEffects
                                    easing.type: Easing.BezierSpline
                                    easing.bezierCurve: M3.animDefaultEffects
                                }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: M3.padMedium
                                // Reserve room for the reveal button on the right.
                                anchors.rightMargin: M3.padSmall + 36 + M3.spaceSmall
                                spacing: M3.spaceMedium

                                // Tonal chip: hue says the file type at a glance.
                                StyledRect {
                                    Layout.alignment: Qt.AlignVCenter
                                    Layout.preferredWidth: 36
                                    Layout.preferredHeight: 36
                                    radius: M3.shapeSmall
                                    readonly property color tone: M3.kindColor(del.kind)
                                    color: Qt.alpha(tone, 0.16)

                                    MaterialIcon {
                                        anchors.centerIn: parent
                                        icon: del.kind
                                        font: M3.iconSmall
                                        color: parent.tone
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 2

                                    // Query hits come pre-marked from the
                                    // model; on the filled current row keep
                                    // the bold but drop the accent colour.
                                    Text {
                                        Layout.fillWidth: true
                                        text: del.nameMarkup
                                        textFormat: Text.StyledText
                                        font: M3.bodyLarge
                                        color: M3.surfaceText
                                        elide: Text.ElideRight
                                        renderType: Text.NativeRendering
                                    }

                                    // Parent folder only: the name is already above.
                                    Text {
                                        Layout.fillWidth: true
                                        text: del.parentPath
                                        font: M3.labelSmall
                                        color: del.ListView.isCurrentItem
                                            ? Qt.alpha(M3.surfaceText, 0.75)
                                            : M3.surfaceTextVariant
                                        elide: Text.ElideMiddle
                                        renderType: Text.NativeRendering
                                    }
                                }

                                // Modified age over size, right-aligned.
                                ColumnLayout {
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 2

                                    Text {
                                        Layout.alignment: Qt.AlignRight
                                        text: del.age
                                        font: M3.labelMedium
                                        color: M3.surfaceTextVariant
                                        renderType: Text.NativeRendering
                                    }

                                    Text {
                                        Layout.alignment: Qt.AlignRight
                                        visible: text.length > 0
                                        text: del.sizeText
                                        font: M3.labelSmall
                                        color: del.ListView.isCurrentItem
                                            ? Qt.alpha(M3.surfaceText, 0.75)
                                            : Qt.alpha(M3.surfaceTextVariant, 0.8)
                                        renderType: Text.NativeRendering
                                    }
                                }
                            }

                            MouseArea {
                                id: ma

                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.LeftButton
                                // Grabbed hand from press; once the native drag
                                // starts the compositor owns the cursor.
                                cursorShape: pressed || root.dragActive ? Qt.ClosedHandCursor : Qt.ArrowCursor

                                // Drag the dragLayer (not the delegate): it
                                // must carry the Drag attached properties
                                // itself for Drag.Automatic to start the
                                // native DnD session.
                                drag.target: dragLayer

                                // Qt reads Drag.imageSource when the drag
                                // starts and the grab is async, so grab on press.
                                onPressed: {
                                    root.ghostName = del.fileName;
                                    root.ghostKind = del.kind;
                                    ghost.grabToImage(function(result) {
                                        root.ghostGrab = result;
                                        dragLayer.Drag.imageSource = result.url;
                                    });
                                }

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
                                    color: M3.surfaceText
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
                                    color: M3.surfaceTextVariant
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
                            // Cursor on the chip's bottom-middle edge so it never covers the name.
                            Drag.hotSpot: Qt.point(ghost.width / 2, ghost.height)
                            Drag.mimeData: {
                                "text/uri-list": del.fileUrl.toString(),
                                "text/plain": del.fullPath
                            }
                            Drag.onDragStarted: {
                                // Keep the selection bar on the row being
                                // dragged.
                                list.currentIndex = del.index;
                                // Automatic mode hides the source item — keep
                                // the row in place (the ghost is `ghost`).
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
                spacing: M3.spaceMedium

                KeyCap { keys: ["enter"]; label: "open" }
                KeyCap { keys: ["shift", "enter"]; label: "location" }
                KeyCap { keys: ["ctrl", "alt", "c"]; label: "copy" }
                KeyCap { keys: ["ctrl", "r"]; label: "rebuild" }
                KeyCap { keys: [":"]; label: "filter" }
                KeyCap {
                    keys: ["esc"]
                    label: root.prefixActive || root.prefixWaiting
                        ? "clear filter"
                        : "quit"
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

    // Drag ghost chip, grabbed into Drag.imageSource on press. Must stay
    // visible (invisible items grab blank), so it lives off-screen instead.
    Item {
        id: ghost

        x: -width - 100
        y: 0
        width: Math.min(240, ghostRow.implicitWidth + 2 * M3.padSmall)
        height: 44

        StyledRect {
            anchors.fill: parent
            radius: M3.shapeMedium
            color: M3.surfaceContainerHigh
            border.width: 1
            border.color: M3.outlineVariant
        }

        RowLayout {
            id: ghostRow

            anchors.fill: parent
            anchors.leftMargin: M3.padSmall
            anchors.rightMargin: M3.padSmall
            spacing: M3.spaceSmall

            StyledRect {
                Layout.alignment: Qt.AlignVCenter
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
                radius: M3.shapeSmall
                readonly property color tone: M3.kindColor(root.ghostKind)
                color: Qt.alpha(tone, 0.16)

                MaterialIcon {
                    anchors.centerIn: parent
                    icon: root.ghostKind
                    font: M3.iconSmall
                    color: parent.tone
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                text: root.ghostName
                font: M3.bodyLarge
                color: M3.surfaceText
                elide: Text.ElideMiddle
                renderType: Text.NativeRendering
            }
        }
    }

    Timer {
        id: flashTimer

        interval: 2200
        onTriggered: footer.text = ""
    }
}
