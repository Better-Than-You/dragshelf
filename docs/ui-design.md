# DragShelf list & footer UI design

Design notes for the selection highlight, list motion and footer key hints.
Code lives in `qml/Main.qml`, `qml/M3.qml` and `qml/components/`.

## 1. Selection colour: text never inverts

**Problem.** The selected row was filled with `secondaryContainer` and its text
used `onSecondaryContainer`. In light-accent schemes (DMS here) the fill was
light, so the text flipped to black while the rest of the palette stayed white.

**Decision.** The selected row keeps the normal text colours in every theme.
`M3.selectionFill` = `Qt.tint(surface, Qt.alpha(primary, 0.22))`: an accent
tint over the surface, so it is as dark or light as the surface and contrast is
the same as an unselected row.

- Row name/path/age/size/reveal icon use `surfaceText` / `surfaceTextVariant`
  on the selected row too.
- Query-hit accent colour and the kind-chip hue are kept on the selected row
  (no longer washed out).
- Bundled and custom palettes need no changes; `secondaryContainer*` is no
  longer read by the list. Tune strength via the `0.22` alpha.

## 2. Sliding selection pill

The per-row fade was replaced by one highlight `Rectangle` (ListView
`highlight`, `highlightFollowsCurrentItem: false`) that slides to the current
row.

- `y = max(0, currentIndex) * (56 + spacing)`, derived from the index, not
  `currentItem.y`, so wrapping last→first works even if the delegate is not
  instantiated. Row height 56 is shared with the delegate.
- `Behavior on y`: `NumberAnimation`, `M3.durationFastEffects` (150 ms),
  `Easing.OutCubic`. Started at 350 ms, shortened because it felt slow.
- The current row's own background is `transparent`; hover tint on other rows is
  unchanged. Durations scale with the shell's animation scale (`motionScale`).

## 3. Animated list scroll

`moveSelection()` no longer calls `positionViewAtIndex`. It computes the
minimal `contentY` that keeps the row visible (clamped to the content range)
and runs `scrollAnim` (`NumberAnimation` on `contentY`, 150 ms, `OutCubic`).
The animation is stopped and retargeted on each key press, so holding an arrow
key does not stack animations. Mouse-wheel scrolling is still Qt's default
flick.

## 4. Footer key hints

`KeyCap { keys: [...]; label: "..." }` draws one small key cap per key followed
by the action text.

| Hint | keys | label |
|---|---|---|
| open | enter | open |
| location | shift, enter | location |
| copy | ctrl, alt, c | copy |
| rebuild | ctrl, r | rebuild |
| filter | `:` | filter |
| esc | esc | quit / clear filter |

Keys with symbols render as Material icons via `MaterialIcon`
(`enter`→`keyboard_return`, `shift`→`shift`, `ctrl`→`keyboard_control_key`,
`alt`→`keyboard_option_key`); other keys render as text. The glyphs were
already in the bundled font subset; only name→codepoint entries were added.

## Drag feedback

While a file is dragged out, the compositor owns the pointer, so the palette
shows the drag through two cues.

- **Ghost chip.** A compact chip (kind icon chip plus file name, max 240 px
  wide, 44 px tall) sits centred above the cursor, which touches its bottom-middle edge. It uses
  `M3.surfaceContainerHigh`, `M3.shapeMedium` and a 1 px `M3.outlineVariant`
  border. It is rendered off-screen and grabbed on press, so it is not seen in
  the palette itself.
- **Source row.** The dragged row dims to opacity 0.4
  (`M3.durationFastEffects`, `M3.animDefaultEffects`) and gets a 2 px
  `M3.primary` border on its row background. Text colours stay `surfaceText`.

Cursor shape cannot change during a Wayland drag, so the chip and the dimmed
row are the only feedback.

## Verification

Headless build + offscreen run show no QML errors. Animation feel, hover and
key-cap rendering need a check in a real Wayland session.
