# AGENTS.md

DragShelf is a Qt6/QML file palette for Wayland (`src/`, `qml/`) with native
drag-and-drop as its reason to exist. It replaces the original fuzzel bash
prototype, which has been deleted from the repo — don't reintroduce it.

User config lives in `$XDG_CONFIG_HOME/dragshelf/` (default
`~/.config/dragshelf/`); the index cache lives at
`$XDG_CACHE_HOME/dragshelf/index` (default `~/.cache/dragshelf/index`).

## Build & verify

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

- `tests/index-backend.sh [binary]` checks the bfd/fd fallback in temporary
  homes (about 5 s). CI (`.github/workflows/ci.yml`) builds with `-Wall
  -Werror` in an Arch container and runs it; pushing a `v*` tag also publishes
  a GitHub release with the binary. Verify by hand with:
  `QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 ./build/dragshelf --verbose`
  (expect it to keep running until killed; any `qml:` errors are failures).
  Real interaction needs a graphical Wayland session.
- `./build/dragshelf --rebuild-index` must exit 0 and rewrite the cache.
- Set `QT_FORCE_STDERR_LOGGING=1`: Qt suppresses `qWarning` on non-TTY stderr,
  which silently hides launch failures behind `QT_QPA_PLATFORM=offscreen`.

## Architecture

- `FileIndexModel` (src/fileindexmodel.cpp) is the whole backend: worker
  threads stream entries into GUI-thread staging in batches; after loading,
  staging is moved into an immutable snapshot that filter workers read
  lock-free. A generation counter (`m_generation`) invalidates stale workers —
  any new data source or query must bump it.
- Scanning: `indexPrograms()` lists `bfd` then `fd` (whichever are on PATH),
  and both scan paths (`rebuildCacheHeadless()` and `rebuild()`) try them in
  that order with the same `indexArguments()`. bfd is optional and pre-alpha:
  keep the fallback, and never surface an error if fd can do the job. In
  `rebuild()`, rows from a failed attempt are kept (`m_seen` drops repeats)
  but the partial line buffer is cleared. `QProcess` emits no `finished()` for
  `FailedToStart`, so `errorOccurred` must also reach `indexProgramDone()`.
  A new rebuild kills the running scan first. `--verbose` logs `index:` lines
  with the program used and why a fallback happened.
- Default ordering is "most useful first": `makeEntry()` stats each path and
  stores a `rankMs` (mtime), with generated/cache/log trees (`build`, `target`,
  `node_modules`, `logs`, …) and any hidden directory except `.config`
  shifted back by `NoisyPenaltyMs`. `entryLess()`
  sorts newest-first, files before dirs on equal timestamps, then by path.
  Both cache loading and `finishBuild()` rank identically — `fd`'s parallel
  walk order is unstable, so ranking is what keeps restart/Ctrl+R consistent.
  `finishBuild()` only re-sorts when the data isn't already sorted (finder
  output), and skips the reset+restream when the identity rows still hold.
- Query scoring (`matchEntry()`): basename tiers first — exact +1000, prefix
  +600, substring +300, any fuzzy basename hit +150 — else fuzzy on the
  home-relative path. Plus `recencyBonus` (0–60, log-decay of age, precomputed
  in `makeEntry()`), so recency only reorders within a tier; `entryLess()`
  breaks remaining ties. `fuzzyMatch()` tightens the match window with a
  backward pass (fzf v1) and folds ASCII case inline — `QChar::toLower()`
  was the filter hot spot. `--verbose` runs `rankingSelfCheck()`.
- Latency: startup and per-keystroke time are a primary goal. `makeEntry()`
  uses raw `::stat`, not `QFileInfo::lastModified()` (local-time conversion
  under a global lock made loads ~4x slower and serialised parallel stats);
  the cache loader stats via `QtConcurrent::blockingMap`. The search debounce
  is one frame (16 ms) — filter workers cancel via `m_generation`, so don't
  raise it to hide work. `--verbose` logs `timing:` lines (QML load, first
  frame, cache rank with read/stat split, per-filter µs).
- Row presentation is computed per visible row in `data()`, never at load or
  in the filter loop: `parentPath` (`~`-relative dir), `kind` (icon name from
  the extension; QML maps it to a chip hue via `M3.kindColor`), `age`/
  `sizeText` from `mtimeSec`/`size` captured by the same `::stat` in
  `makeEntry()`, and `nameMarkup` (StyledText basename; the contiguous hit
  when the name contains the query, else the greedy subsequence, coloured
  with `highlightColor` which QML sets to `M3.primary`). The old per-entry
  truncated display path is gone — it was the only thing it fed, and
  dropping it cut cache load ~20%.
- Cache format: raw absolute paths, one per line. Legacy caches are
  `display\tfull`; the loader splits at the first tab and uses only the full
  path. On first run a legacy `~/.cache/fuzzel_file_idx` is renamed into the
  new cache location.
- Prefix filters: `setFilter()` splits a leading trigger (`:` by default) and
  a category prefix (`:/` folders, `:i` images, `:v` videos, `:d` documents,
  `:f` files) into a fuzzy query plus a category. `categoryMatches()` uses the
  entry's `isDir` flag or its extension. The trigger and per-category prefixes
  are configurable; QML asks `prefixState()`/`prefixQuery()`/`prefixCategory()`/
  `prefixToken()` so the parsing rules live in one place. `prefixState()`
  reports none/waiting/active/invalid; QML clears the field on `invalid` and
  Escape strips an active prefix before it falls back to quitting.
- The field shows only the query once a filter is active: `Main.qml` keeps the
  hidden token in `activePrefixToken` and `qml/components/SearchField.qml`
  renders a category chip (`filterLabel`/`filterIcon`) in place of the search
  icon. Backspace on an empty filtered query closes the filter (clears the
  chip and shows the unfiltered list). Handle it in the field's
  `Keys.onPressed`: a focused TextField accepts ShortcutOverride for
  Backspace, so a window-level `Shortcut { sequence: "Backspace" }` never
  fires. Keep the hidden token and the field text separate when changing this.
- Config creation: `ensureConfigFiles()` runs at startup and writes defaults
  if missing. `excluded_dirs.txt` is seeded from the old caelestia/legacy
  locations so existing exclude rules survive; `config.json` holds
  `auto_update`, `auto_update_interval_minutes`, `transparency`
  (`enabled`/`base`), `theme` (default `"auto"`, see Theme below), `prefix`
  (the filter trigger), and one flat key per category (`files`, `folder`,
  `images`, `videos`, `documents`). A template
  lives in `config.json.example`. DragShelf reads `transparency` from its own
  config first, else falls back to `appearance.transparency` in the caelestia
  shell config, else stays opaque.
- Single instance: main.cpp acquires a `QLockFile` in the runtime directory
  before creating `QGuiApplication`; a duplicate launch pokes a `QLocalServer`
  socket and exits, raising the existing window (best-effort on Wayland). The
  headless `--rebuild-index` path bypasses this and keeps its own cache lock.
- Auto-update: `start()` loads the existing cache immediately, then
  `maybeStartBackgroundUpdate()` compares the cache mtime against the
  configured interval and spawns `dragshelf --rebuild-index` detached. The
  headless branch in main.cpp constructs a `QCoreApplication` *before* any
  `QGuiApplication`, so it never touches the compositor. `rebuildCacheHeadless()`
  uses a `QLockFile` to coalesce overlapping launches and writes via
  `QSaveFile`. The user sees the fresh index on the next launch.
- `dragshelf --rebuild-index` is also safe to call manually or from a timer.
- `DRAGSHELF_HOME` (demo recordings) replaces `QDir::homePath()` as the index
  root and `~` for display (`indexRoot()`), and moves the dragshelf config
  and cache under it, ignoring `XDG_*`. Shell schemes, the niri frame and
  launched apps keep the real home. `demo/setup.py` builds a sandbox:
  showcase files with recent mtimes, sparse filler with old ones. Every
  folder gets an old mtime too, or new folders would outrank the files.
  `demo/demo-mode` puts a wrapper in `~/.local/bin`, which comes before
  `/usr/local/bin` in niri's PATH. An installed binary already there is
  moved to `dragshelf.pre-demo` and restored by `demo/demo-mode off`.
- QML type registration needs `target_include_directories(... PRIVATE src)`
  because the generated registrar includes `<fileindexmodel.h>`.

## Drag-and-drop

- `Drag.dragType: Drag.Automatic` only starts the native Wayland DnD session if
  the item that `MouseArea.drag.target` points at carries the `Drag.*` attached
  properties itself — attaching them to a parent while dragging an invisible
  proxy child silently yields no drag at all (no drop, no
  `Drag.onDragStarted`).
- Never drag a ListView delegate directly either: the view owns its x/y, so
  resetting it to 0,0 slams the row to the top of the content — drag an inner
  wrapper Item instead.
- Force `visible = true` on the drag source in both `onDragStarted` and
  `onDragFinished`; Automatic mode hides it around the drag.
- No `Drag.imageSource` means no drag icon on Wayland. Qt gives `QDrag` no
  pixmap on Linux (the auto-grab only exists on Android), so QtWayland sends an
  empty 1x1 icon. Main.qml grabs an off-screen `ghost` chip on each row's press
  into `dragLayer.Drag.imageSource`; the `ItemGrabResult` is kept in
  `root.ghostGrab` so its `image://` URL stays valid. Grab on press because the
  grab is async and Qt reads `imageSource` only when the drag starts. The ghost
  must stay `visible: true` (invisible items grab blank), so it sits at
  `x: -width - 100`. `Drag.hotSpot` puts the cursor on the chip's bottom-middle edge (chip above it, name unobscured). The
  source row dims and gets a primary outline while `dragging`. Only a real
  Wayland session can verify this.
- The palette closes once a drag started — on `onDragFinished` or the dragged
  row's mouse release, whichever lands first.
- Each row's reveal button (`folder_open`, right side) is declared *after* the
  drag `MouseArea` so it stacks above it and takes clicks without starting a
  drag. Shift+Enter does the same for the current row via
  `FileIndexModel::openContainingFolderAt()`: directories open themselves,
  files open their parent directory, then the palette quits. Reveal resolves
  `inode/directory` through `xdg-mime` and launches the `.desktop` `Exec`
  itself; `QDesktopServices::openUrl` can report success on portal-enabled
  desktops without a file manager ever appearing.

## Window lifecycle

- No quit-on-focus-loss: the target desktop uses Hyprland
  `input.follow_mouse = 1`, so the palette loses active focus whenever the
  cursor hovers off it — auto-close on deactivation made the window impossible
  to keep open. Escape is the only dismiss (plus open/drag completion); when a
  prefix filter is active, the first Escape strips the prefix (keeping the
  query) and the next one closes the palette.
  Under Hyprland, quitting on focus loss also cancels an in-flight DnD before
  the drop target sees it.
- Run with `--verbose` to log DnD start/finish and QML diagnostics to stderr.
- Opening (`FileIndexModel::openAt`) must not delegate blindly to `xdg-open`:
  it ignores `Terminal=true`, so a terminal editor default (micro/nano) dies
  with "open /dev/tty: no such device or address". DragShelf resolves the
  default .desktop handler via `xdg-mime`, and wraps terminal-required apps in
  `xdg-terminal-exec`, `$TERMINAL`, or a known terminal emulator.

## Packaging

- The binary is self-contained: main.cpp calls `engine.addImportPath("qrc:/")`
  because `qt_add_qml_module` only bakes a *filesystem* qmldir into the build
  dir — without the resource-root import path, installed copies die with
  "Module contains no type named Main".
- QML module URI is `DragShelf`; the Wayland app_id is `dragshelf`.
- Install with `cmake --install build` or
  `install -Dm755 build/dragshelf ~/.local/bin/dragshelf`.

## Desktop integration

- Live shell config: `~/.config/caelestia/hypr-user.lua` binds
  `vars.kbFileSearch` (ALT+Space) to `hl.dsp.exec_cmd("~/.local/bin/dragshelf", …)`.
  The old `caelestia:file_search` IPC/`CustomShortcut` setup is retired —
  `Quickshell.execDetached` was a silent no-op for GUI children, so Hypr
  dispatch is the supported path.
- The old fuzzel scripts under `~/.local/bin/file_search/` and
  `~/.config/caelestia/file_search/` are dead; their exclude lists are only
  read once to seed `~/.config/dragshelf/excluded_dirs.txt`.
- Theme source (`Theme`, src/theme.cpp): `config.json` `theme` picks the
  colours. `"auto"` tries the shell schemes: on niri (`XDG_CURRENT_DESKTOP`
  contains `niri`) DMS `$XDG_CACHE_HOME/dms/dms-colors.json` goes first, then
  caelestia `$XDG_STATE_HOME/caelestia/scheme.json`; elsewhere the order is
  reversed. The first that yields colours wins. `"default"` skips loading and
  keeps the M3 baseline; any other value is a palette name, tried in
  `~/.config/dragshelf/themes/<name>.json`, then the bundled `themes/*.json`
  compiled in at `:/DragShelf/themes/`. An unknown name logs a qWarning and
  falls back to default. Font/padding/rounding/spacing/transparency overrides
  still come only from `~/.config/caelestia/shell.json` (DMS typography is not
  read). Those caelestia paths are intentional — only the app name changed.
  Colours are read once at startup, so a running palette won't live-reload on
  wallpaper change (short-lived window, restart is fine). Verify with
  `--verbose`: it logs `theme: source <dms|caelestia|palette:NAME|default>`.
- Window frame on niri: DMS's generated `~/.config/niri/dms/layout.kdl` has a
  catch-all window-rule (`geometry-corner-radius`, `clip-to-geometry`, plus a
  2px focus ring drawn around the window). `Theme::loadCompositorFrame()`
  reads that radius when `XDG_CURRENT_DESKTOP` contains `niri`; then
  `Theme.compositorFrame` is true, the panel uses `Theme.frameRadius` and
  drops its own 1px outline. Otherwise (Hyprland) the panel keeps
  `shapeExtraLarge` and draws its outline. Mismatched radii showed as blurred
  wedges between niri's ring and the panel corners, plus a doubled border.
  `--verbose` logs `theme: frame <compositor|own> radius N`.
- Palette files: `Theme::loadColourFile` accepts the caelestia shape
  (`{"mode","colours":{camelCase:"rrggbb"}}`) and the DMS shape
  (`{"mode","colors":{"dark"|"light":{snake_case:"#rrggbb"}}}`), normalises
  keys to camelCase and strips `#`, dropping invalid colours. Roles are M3
  names (`onSurface`, `surfaceContainerHigh`, `primaryContainer`, …); missing
  roles fall back to the M3.qml baseline. New bundled palettes must be listed
  under RESOURCES in CMakeLists.txt or they won't be compiled in.
- UI layer: `qml/M3.qml` is a QML singleton exposing Material 3 colour roles,
  typography, shape/spacing and motion tokens. Colour roles call
  `Theme.color(role, fallback)` so the active scheme wins and the built-in
  M3 baseline only fills gaps. Components under `qml/components/`:
  `StyledRect` (tonal surface), `StyledText`, `MaterialIcon`, `SearchField`,
  `KeyCap`; `qml/Main.qml` composes the palette. Bundled fonts are registered
  in `src/main.cpp` from `:/DragShelf/assets/fonts/`.
- Do **not** name QML properties `on<Capital>` (e.g. `onSurface`,
  `onPrimary`): QML treats those as signal-handler names and the value
  silently resolves to black. The token layer uses `surfaceText`,
  `surfaceTextVariant`, `primaryText`, `secondaryContainerText`, etc.
- `assets/fonts/MaterialSymbolsRounded.ttf` is a small PUA subset with no
  ligature rules, so `MaterialIcon` maps icon names ("search", "folder",
  "description", …) to their private-use codepoints; unknown names fall
  through as literal text.
- List/footer UI (selection colour, sliding pill, animated scroll, key-cap
  hints) is documented in `docs/ui-design.md`. Selected rows must keep
  `surfaceText` colours (fill is `M3.selectionFill`); never colour text with
  `*ContainerText` on a light fill.
