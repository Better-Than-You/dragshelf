import QtQuick
import DragShelf

// Material Symbols Rounded glyph.
//
// The bundled subset maps icons by Unicode private-use codepoint rather than
// by ligature, so `icon` is resolved through a small name table. Unknown names
// fall through to the raw string (useful when a full ligature font is
// installed system-wide).
Text {
    id: root

    property string icon: ""

    readonly property var glyphs: ({
        // Search & Navigation
        "search": "\ue8b6",
        "home": "\ue88a",
        "open_in_new": "\ue895",
        "menu": "\ue5d2",

        // Actions & Controls
        "close": "\ue5cd",
        "add": "\ue145",
        "check": "\ue5ca",
        "refresh": "\ue5d5",          // Standard refresh (e028 is autorenew)
        "autorenew": "\ue028",
        "save": "\ue161",
        "delete": "\ue872",
        "info": "\ue88e",
        "star": "\ue838",

        // Containers
        "folder": "\ue2c7",
        "folder_open": "\ue2c8",
        "folder_zip": "\ueb2c",
        "zip": "\ueb2c",
        "archive": "\ue149",

        // Source Code & Terminal
        "code": "\ue86f",
        "html": "\ueb36",
        "css": "\ueb35",
        "javascript": "\ueb3b",
        "data_object": "\ueb7b",
        "json": "\ueb7b",
        "terminal": "\ueb8e",

        // Documents
        "description": "\ue873",
        "article": "\ueef6",
        "note": "\ue06f",
        "sticky_note_2": "\ue8fc",
        "draft": "\ue66d",
        "text_snippet": "\uf1c6",
        "pdf": "\ue415",
        "picture_as_pdf": "\ue415",
        "book": "\ue865",
        "grid_on": "\ue3ec",

        // Markdown & Documents
        "markdown": "\uf552",          // Document with code brackets (<>)
        "md": "\uf552",
        "csv": "\ue265",               // Spreadsheet table (table_view)
        "xlsx": "\ue265",
        "table_chart": "\ue265",

        // Blank / Unknown File Fallback
        "file": "\ue06f",              // Clean document outline
        "unknown": "\ue06f",
        "files": "\ue06f",
        "insert_drive_file": "\ue06f",

        // Images & Visual Media
        "image": "\ue3f4",
        "photo": "\ue410",
        "photo_library": "\ue413",

        // Video & Audio
        "movie": "\ue02c",
        "play_circle": "\ue1c4",
        "music_note": "\ue405",
        "audiotrack": "\ue3a1",
        "library_music": "\ue030",

        // Keyboard keys (footer hints)
        "key_enter": "\ue31b",
        "key_shift": "\ue5d8"
    })

    text: glyphs[icon] !== undefined ? glyphs[icon] : glyphs["file"]
    font: M3.iconMedium
    color: M3.surfaceTextVariant
    renderType: Text.NativeRendering
    textFormat: Text.PlainText
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    lineHeight: 1.0

    Behavior on color {
        ColorAnimation {
            duration: M3.durationDefaultEffects
            easing.type: Easing.BezierSpline
            easing.bezierCurve: M3.animDefaultEffects
        }
    }
}
