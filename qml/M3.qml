pragma Singleton

import QtQuick
import DragShelf

// QML-side Material 3 token layer.
//
// Colour roles come from the caelestia wallpaper scheme when available and
// fall back to an M3 baseline palette otherwise. Typography, shape, spacing
// and motion tokens mirror the Atlas/Wormhole design system so DragShelf
// feels like part of the same suite.
QtObject {
    readonly property bool light: Theme.light

    function role(name, darkFallback, lightFallback) {
        return Theme.color(name, light ? lightFallback : darkFallback);
    }

    // --- Colour roles -------------------------------------------------------
    // NOTE: roles are deliberately NOT named onSurface/onPrimary/etc. QML
    // treats `on<Capital>` names as signal handlers, so such properties
    // silently resolve to black. `surfaceText` == M3 onSurface, etc.
    readonly property color background: role("background", "#151820", "#f7f8fa")
    readonly property color backgroundText: role("onBackground", "#e7e9ee", "#1a1d23")
    readonly property color surface: role("surface", "#151820", "#f7f8fa")
    readonly property color surfaceDim: role("surfaceDim", "#101218", "#e8e9ed")
    readonly property color surfaceBright: role("surfaceBright", "#2a2f3a", "#f7f8fa")
    readonly property color surfaceContainerLowest: role("surfaceContainerLowest", "#0b0d12", "#ffffff")
    readonly property color surfaceContainerLow: role("surfaceContainerLow", "#181b24", "#f2f3f7")
    readonly property color surfaceContainer: role("surfaceContainer", "#1d212b", "#eceef4")
    readonly property color surfaceContainerHigh: role("surfaceContainerHigh", "#242834", "#e6e8ef")
    readonly property color surfaceContainerHighest: role("surfaceContainerHighest", "#2c3140", "#e0e2ea")
    readonly property color surfaceText: role("onSurface", "#e7e9ee", "#1a1d23")
    readonly property color surfaceVariant: role("surfaceVariant", "#3a3f4f", "#d7dbe7")
    readonly property color surfaceTextVariant: role("onSurfaceVariant", "#c0c4d0", "#444854")
    readonly property color inverseSurface: role("inverseSurface", "#e7e9ee", "#2f323a")
    readonly property color inverseSurfaceText: role("inverseOnSurface", "#2f323a", "#f2f3f7")
    readonly property color outline: role("outline", "#8a8f9f", "#747883")
    readonly property color outlineVariant: role("outlineVariant", "#3a3f4f", "#c4c7d3")
    readonly property color shadow: role("shadow", "#000000", "#000000")
    readonly property color scrim: role("scrim", "#000000", "#000000")
    readonly property color surfaceTint: role("surfaceTint", "#b6c6ee", "#4f5f81")
    // Selected-row fill: a tint of the accent over the surface, so text keeps
    // the normal surfaceText colour in every theme (never flips light/dark).
    readonly property color selectionFill: Qt.tint(surface, Qt.alpha(primary, 0.22))
    readonly property color primary: role("primary", "#b6c6ee", "#4f5f81")
    readonly property color primaryText: role("onPrimary", "#273858", "#ffffff")
    readonly property color primaryContainer: role("primaryContainer", "#425274", "#d9e3ff")
    readonly property color primaryContainerText: role("onPrimaryContainer", "#d9e3ff", "#0e1a2f")
    readonly property color secondary: role("secondary", "#bfc6dc", "#545b6e")
    readonly property color secondaryText: role("onSecondary", "#2a3142", "#ffffff")
    readonly property color secondaryContainer: role("secondaryContainer", "#3a4258", "#dbe2f9")
    readonly property color secondaryContainerText: role("onSecondaryContainer", "#dbe2f9", "#151b2c")
    readonly property color tertiary: role("tertiary", "#d9b9ff", "#6b4fa3")
    readonly property color tertiaryText: role("onTertiary", "#3a255c", "#ffffff")
    readonly property color tertiaryContainer: role("tertiaryContainer", "#523a7a", "#f0e0ff")
    readonly property color tertiaryContainerText: role("onTertiaryContainer", "#f0e0ff", "#250c47")
    readonly property color error: role("error", "#ffb4ab", "#ba1a1a")
    readonly property color errorText: role("onError", "#690005", "#ffffff")
    readonly property color errorContainer: role("errorContainer", "#93000a", "#ffdad6")
    readonly property color errorContainerText: role("onErrorContainer", "#ffdad6", "#410002")

    // --- Transparency -------------------------------------------------------
    // Surface opacity comes from DragShelf's config.json (or the caelestia
    // shell when unset); 1.0 keeps the palette fully opaque.
    readonly property real surfaceOpacity: Theme.transparencyEnabled
        ? Theme.transparencyBase : 1.0

    // --- Tonal elevation ----------------------------------------------------
    // The caelestia "hard" scheme compresses surfaces toward black, so the
    // raw container roles barely separate. Composite a little of the content
    // colour into the base surface to keep the M3 layer hierarchy legible
    // without abandoning the shell palette. The composite is alpha-blended so
    // the window stays translucent down to the wallpaper.
    readonly property color surfaceRaisedLow: Qt.alpha(
        Qt.tint(surface, Qt.alpha(surfaceText, 0.05)), surfaceOpacity)
    readonly property color surfaceRaised: Qt.alpha(
        Qt.tint(surface, Qt.alpha(surfaceText, 0.09)), surfaceOpacity)
    readonly property color surfaceRaisedHigh: Qt.alpha(
        Qt.tint(surface, Qt.alpha(surfaceText, 0.13)), surfaceOpacity)
    readonly property color surfaceRaisedHighest: Qt.alpha(
        Qt.tint(surface, Qt.alpha(surfaceText, 0.17)), surfaceOpacity)

    // --- Shape tokens -------------------------------------------------------
    readonly property int shapeExtraSmall: Theme.roundExtraSmall
    readonly property int shapeSmall: Theme.roundSmall
    readonly property int shapeMedium: Theme.roundMedium
    readonly property int shapeLarge: Theme.roundLarge
    readonly property int shapeExtraLarge: Theme.roundExtraLarge
    readonly property int shapeFull: Theme.roundFull

    // --- Spacing / padding tokens ------------------------------------------
    readonly property int spaceExtraSmall: Theme.spacingExtraSmall
    readonly property int spaceSmall: Theme.spacingSmall
    readonly property int spaceMedium: Theme.spacingMedium
    readonly property int spaceLarge: Theme.spacingLarge
    readonly property int padExtraSmall: Theme.padExtraSmall
    readonly property int padSmall: Theme.padSmall
    readonly property int padMedium: Theme.padMedium
    readonly property int padLarge: Theme.padLarge

    // --- Typography ---------------------------------------------------------
    readonly property font titleLarge: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.titleLarge),
        weight: Font.Medium
    })
    readonly property font titleMedium: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.titleMedium),
        weight: Font.Medium
    })
    readonly property font bodyLarge: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.bodyMedium),
        weight: Font.Normal
    })
    readonly property font bodyMedium: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.bodySmall),
        weight: Font.Normal
    })
    readonly property font labelLarge: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.labelLarge),
        weight: Font.Medium
    })
    readonly property font labelMedium: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.labelMedium),
        weight: Font.Medium
    })
    readonly property font labelSmall: Qt.font({
        family: Theme.sansFamily,
        pointSize: Math.round(Theme.labelSmall),
        weight: Font.Medium
    })
    readonly property font monoSmall: Qt.font({
        family: Theme.monoFamily,
        pointSize: Math.round(Theme.monoSmall),
        weight: Font.Normal
    })
    readonly property font monoMedium: Qt.font({
        family: Theme.monoFamily,
        pointSize: Math.round(Theme.monoMedium),
        weight: Font.Normal
    })

    // --- Icon font ----------------------------------------------------------
    readonly property font iconSmall: Qt.font({
        family: Theme.iconFamily,
        pointSize: Math.round(Theme.iconSmall)
    })
    readonly property font iconMedium: Qt.font({
        family: Theme.iconFamily,
        pointSize: Math.round(Theme.iconMedium)
    })
    readonly property font iconLarge: Qt.font({
        family: Theme.iconFamily,
        pointSize: Math.round(Theme.iconLarge)
    })

    // --- File-type tones ---------------------------------------------------
    // Hue per row kind (FileIndexModel KindRole icon name) for the icon chip;
    // pastel on dark schemes, deep on light ones. Unknown kinds stay neutral.
    readonly property var kindTones: ({
        "movie":       ["#f4a7c0", "#a3385e"],
        "image":       ["#9fd8a0", "#2f6e33"],
        "music_note":  ["#e7a8e8", "#8a3a8c"],
        "description": ["#a9c7f5", "#2f5b9c"],
        "markdown":    ["#a9c7f5", "#2f5b9c"],
        "pdf":         ["#f2a49a", "#a33a2c"],
        "table_chart": ["#8fd6cc", "#1f6b62"],
        "folder":      ["#f2c97a", "#8a5d00"],
        "code":        ["#c8b0f0", "#5f43a0"],
        "terminal":    ["#e6d58a", "#6e5e00"],
        "folder_zip":  ["#f0b48a", "#8f4b16"]
    })
    function kindColor(kind) {
        const tone = kindTones[kind];
        return tone ? tone[light ? 1 : 0] : surfaceTextVariant;
    }

    // --- Motion (scaled by the shell's appearance.anim.durations.scale) ----
    readonly property real motionScale: Theme.animScale
    readonly property int durationFastEffects: Math.max(1, Math.round(150 * motionScale))
    readonly property int durationDefaultEffects: Math.max(1, Math.round(200 * motionScale))
    readonly property int durationSlowEffects: Math.max(1, Math.round(300 * motionScale))
    readonly property int durationFastSpatial: Math.max(1, Math.round(350 * motionScale))
    readonly property int durationDefaultSpatial: Math.max(1, Math.round(500 * motionScale))
    readonly property int durationSlowSpatial: Math.max(1, Math.round(650 * motionScale))

    readonly property var animDefaultEffects: [0.2, 0.0, 0.0, 1.0]
    readonly property var animFastSpatial: [0.42, 0.0, 0.2, 1.0]
    readonly property var animSlowEffects: [0.2, 0.0, 0.0, 1.0]
}
