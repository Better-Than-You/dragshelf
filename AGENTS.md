# AGENTS.md

Two implementations of the same tool: a Qt6/QML launcher (`src/`, `qml/`, the primary one, with native Wayland drag-and-drop) and the original fuzzel bash scripts it replaces (`file_search/`). Both share `$HOME/.cache/fuzzel_file_idx` and exclude rules at `$HOME/.local/bin/file_search/excluded_dirs.txt`.

## Qt app: build & verify

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
```

- No tests or CI. Verify with `QT_QPA_PLATFORM=offscreen ./build/caelestia-file-search` (catches QML load errors headlessly); real interaction needs a graphical Wayland session.
- `FileIndexModel` (src/fileindexmodel.cpp) is the whole backend: worker threads stream entries into GUI-thread staging in batches; after loading, staging is moved into an immutable snapshot that filter workers read lock-free. A generation counter (`m_generation`) invalidates stale workers — any new data source or query must bump it.
- Cache format: legacy lines are `display\tfull`; the Qt loader splits at the first tab and uses only the full path. New caches written by the Qt rebuild are raw paths.
- QML type registration needs `target_include_directories(... PRIVATE src)` because the generated registrar includes `<fileindexmodel.h>`.
- Drag-and-drop: `Drag.dragType: Drag.Automatic` only starts the native Wayland DnD session if the item that `MouseArea.drag.target` points at carries the `Drag.*` attached properties itself — attaching them to a parent while dragging an invisible proxy child silently yields no drag at all (no drop, no `Drag.onDragStarted`). Never drag a ListView delegate directly either: the view owns its x/y, so resetting it to 0,0 slams the row to the top of the content — drag an inner wrapper Item instead. Automatic mode also hides the source item around the drag (its render becomes the ghost); force `visible = true` in both `onDragStarted` and `onDragFinished`. The palette closes once a drag started — on `onDragFinished` or the dragged row's mouse release, whichever lands first. Never close on focus loss alone: under Hyprland `follow_mouse=1` focus vanishes the instant the ghost leaves the window, and quitting there kills Qt and cancels the DnD mid-flight before the drop target sees it.
- No quit-on-focus-loss: the target desktop uses Hyprland `input.follow_mouse = 1`, so the palette loses active focus whenever the cursor hovers off it — auto-close on deactivation made the window unkillable-to-keep-open. Escape is the only dismiss. Run with `--verbose` to log DnD start/finish and QML diagnostics to stderr.
- The binary is self-contained: main.cpp calls `engine.addImportPath("qrc:/")` because qt_add_qml_module only bakes a *filesystem* qmldir into the build dir — without the resource-root import path, installed copies die with "Module contains no type named Main". Smoke tests must check exit codes and set `QT_FORCE_STDERR_LOGGING=1`: Qt suppresses qWarning on non-TTY stderr, which silently hid every launch failure behind `QT_QPA_PLATFORM=offscreen`.
- Shell integration (live: ~/.config/quickshell/caelestia, fork: ~/Projects/phoenix-shell): `CustomShortcut` + `IpcHandler` named `file_search` in modules/Shortcuts.qml spawn the binary via Hypr dispatch (`Quickshell.execDetached` was a silent no-op for GUI children). Hyprland bind: ALT+Space → `hl.dsp.global("caelestia:file_search")`. Exclude rules now live at `~/.config/caelestia/file_search/excluded_dirs.txt` (legacy path still honored as fallback); the installed fuzzel script is retired (`exit 0` stub).
- Theming (`Theme`, src/theme.cpp): the palette reads the shell's wallpaper-generated scheme from `$XDG_STATE_HOME/caelestia/scheme.json` (the same file `Colours.qml` watches) and font/padding/rounding/spacing/transparency overrides from `~/.config/caelestia/shell.json`. The QML currently renders the original fuzzel-matching hardcoded palette/fonts/padding — the dynamic M3 variant (`Theme.color(role, fallback)` + token fonts/sizes) is kept as a commented-out block at the top of qml/Main.qml; swap it in to re-enable. Colours are read once at startup — a running palette won't live-reload on wallpaper change (short-lived window, restart is fine). Verify discovery with `--verbose`: it logs "theme: shell scheme …" vs "theme: … fallbacks".

## Bash scripts

Standalone bash scripts for a fuzzel-based file search/launcher on a Wayland desktop (caelestia shell). Verify changes with `bash -n <script>` and by running them manually.

## Critical: hardcoded install path

Both scripts resolve the exclude list at `$HOME/.local/bin/file_search/excluded_dirs.txt` — not relative to the script location. Running from this repo checkout silently skips excludes. To test properly, sync to that path first:

```sh
cp file_search/*.sh file_search/excluded_dirs.txt ~/.local/bin/file_search/
```

## How it works

- `file_search.sh` — lazily builds cache `$HOME/.cache/fuzzel_file_idx` if missing (`fd --type f --type d` over all of `$HOME`, formatted via awk), then shows a `fuzzel --dmenu` picker. Exit code 0 → `xdg-open`; exit code 10 (fuzzel `custom-1`, bound to Ctrl+Alt+c) → copy full path via `wl-copy` + caelestia toast.
- `update_file_index.sh` — deletes and rebuilds the cache only; run it after changing `excluded_dirs.txt`.
- Display paths in the cache are tab-separated (`short_display\tfull_path`); awk truncates long names/paths for display only.

## Gotchas

- `file_search.sh` appends `[key-bindings]` / `custom-1=Control+Mod1+c` to `~/.config/fuzzel/fuzzel.ini` if the last two lines don't match exactly — it mutates user fuzzel config on every run check.
- `excluded_dirs.txt` entries become raw `fd --exclude` patterns (fnmatch globs); blank lines and `#` comments are skipped.
- Runtime deps: `fd`, `fuzzel`, `wl-copy`, `xdg-open`, and `caelestia shell` CLI for toasts. Requires a graphical Wayland session — can't be exercised headlessly beyond cache generation.
