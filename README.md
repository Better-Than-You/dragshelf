# DragShelf

A fast Qt6/QML file palette for Hyprland/Wayland whose core feature is
**native drag-and-drop** — grab any result and drop it straight into
browsers, Dolphin, editors or terminals.

DragShelf grew out of a fuzzel-based bash prototype; the Qt app fully replaces
it and the old scripts are gone. The palette still uses the same `fd`-powered
index, now with configurable excludes and automatic background refreshes.

## Features

- Instant popup window; the index loads asynchronously in batches so the UI
  never blocks, even on first run while `fd` builds the cache.
- Fuzzy filtering (fzf-style scoring: consecutive runs, path-separator
  bonuses, start-of-string hits), matched against full paths, ranked results.
- Native drag-and-drop out of the list via `text/uri-list` (+ `text/plain`
  fallback so terminals receive a plain absolute path).
- Rows show the filename, with the characters you typed highlighted, and its
  folder beneath it (`~`-relative). A colour-coded chip marks the file type
  (video, image, document, code, folder, …), and the right side shows how
  long ago it was modified plus its size.
- Enter opens with the system default handler; terminal-only editors
  (`Terminal=true` .desktop entries such as micro/nano) are launched inside a
  terminal. `Ctrl+Alt+C` copies the absolute path.
- Configurable index auto-refresh, exclude rules, and cache location.
- Theming: follows the wallpaper-generated colours of the DMS (niri) or
  caelestia shell when available, or a bundled/custom palette via `theme`;
  fonts and spacing follow caelestia's shell config. Built-in fallbacks.

## Dependencies (Arch Linux)

```sh
sudo pacman -S --needed qt6-base qt6-declarative cmake fd
```

Optional: `wl-clipboard` is *not* required (clipboard uses Qt natively);
the `caelestia` CLI is used for toasts when available. No `.desktop` file is
needed — the binary embeds its QML module and works from any location.

## Build & install

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
install -Dm755 build/dragshelf ~/.local/bin/dragshelf
# or system-wide:
sudo cmake --install build
```

## Configuration

All user configuration lives in `~/.config/dragshelf/` (or
`$XDG_CONFIG_HOME/dragshelf/`). Both files are created with defaults on first
run.

### `excluded_dirs.txt`

One `fd --exclude` glob per line. Blank lines and lines starting with `#` are
ignored. Example:

```
node_modules
target
.git
.cache
development
```

On first run the file is seeded from the old locations
(`~/.config/caelestia/file_search/excluded_dirs.txt`, then
`~/.local/bin/file_search/excluded_dirs.txt`) so existing rules carry over.

### `config.json`

```json
{
    "auto_update": true,
    "auto_update_interval_minutes": 60,
    "transparency": {
        "enabled": true,
        "base": 0.85
    },
    "theme": "auto",
    "prefix": ":",
    "files": "f",
    "folder": "/",
    "images": "i",
    "videos": "v",
    "documents": "d"
}
```

A ready-to-copy template lives in [`config.json.example`](config.json.example).

- `auto_update` — when `true`, refresh the index after the cache gets older
  than the interval. Set to `false` to rebuild only when the cache is missing
  or when you press `Ctrl+R`.
- `auto_update_interval_minutes` — how old the cache may get before a
  background refresh, clamped to 1 minute … 7 days.
- `transparency.enabled` — `true` renders the palette surface translucent;
  `false` keeps it fully opaque.
- `transparency.base` — surface opacity from `0.0` (invisible) to `1.0`
  (opaque), clamped. When the `transparency` block is omitted entirely,
  DragShelf mirrors `appearance.transparency` from the caelestia shell config;
  with neither present it stays opaque. The value is read at startup, so
  restart the palette after editing it.
- `theme` — colour source. `"auto"` (default) follows the wallpaper-generated
  scheme of the DMS or caelestia shell (on niri DMS is tried first). `"default"`
  uses the built-in colours. Any other value is a palette name:
  `catppuccin-mocha`, `gruvbox-dark` and `nord` are bundled, and
  `~/.config/dragshelf/themes/<name>.json` overrides or adds to them. An unknown
  name logs a warning and uses the built-in colours.
- `prefix` — the character that starts a filter (`:` by default). The category
  keys below map a category to the key typed after it: `:/` folders, `:i`
  images, `:v` videos, `:d` documents, `:f` files. Category prefixes are one
  character; setting one to `""` disables it. A nested
  `"prefixes": { … }` object is also accepted.
- Once a valid prefix is typed, the `:/`-style token disappears from the field
  and a category chip (icon + name) at the start of the field shows the active
  filter. Inside a filter, Escape removes the chip but keeps the query and
  returns to a normal search; a second Escape closes the palette. Backspace on
  an empty filtered query closes the filter (the chip disappears and the
  unfiltered list returns). Typing an unknown prefix (`:x`) clears the whole
  field.

A refresh never blocks the current palette: DragShelf loads the existing cache
immediately and spawns a headless `dragshelf --rebuild-index` process. The next
launch uses the freshly built index. Missing or invalid config values fall back
to the defaults above.

Cache location: `~/.cache/dragshelf/index` (or `$XDG_CACHE_HOME/dragshelf/index`).
A legacy `~/.cache/fuzzel_file_idx` is migrated automatically on first run.

## Desktop integration

Bind it in Hyprland (`~/.config/caelestia/hypr-user.lua`):

```lua
local home = os.getenv("HOME")

hl.bind(
    vars.kbFileSearch,
    hl.dsp.exec_cmd(home .. "/.local/bin/dragshelf", {
        float = true,
        size = { 800, 600 },
        center = true,
    })
)
```

Only one palette runs at a time: launching DragShelf while it is already open
raises the existing window (best-effort under Wayland) and exits. It quits on
Escape (after clearing an active prefix filter, if any), after opening a file
or revealing its location, or after a drag completes — deliberately *not* on
focus loss, which `input.follow_mouse = 1` setups would trigger on every stray
hover.

The Wayland app_id is `dragshelf`; use that in floating/pinned window rules.

## Keybindings (in-app)

| Key         | Action                          |
|-------------|---------------------------------|
| type        | fuzzy filter                    |
| `:…`        | category prefix (see config)    |
| Up / Down   | move selection                  |
| Enter       | open selected file (`xdg-open`) |
| Shift+Enter | open containing folder          |
| Ctrl+Alt+C  | copy absolute path              |
| Ctrl+R      | drop cache and rebuild index    |
| Escape      | clear filter, then quit         |
| mouse drag  | native drag-and-drop of the row |

The folder icon on the right edge of every row opens the same location with a
click: files reveal their parent directory, directories open themselves. The
file manager is resolved from the `inode/directory` default via `xdg-mime`
(falling back to `gio open`/`xdg-open`), and the palette closes after launching
it.

## Command line

- `dragshelf` — open the palette.
- `dragshelf --verbose` — log DnD start/finish and QML diagnostics to stderr.
- `dragshelf --rebuild-index` — rebuild the cache headlessly (used internally
  for background auto-updates; safe to run from a timer or manually).

## Notes

- First run (or a missing cache) triggers a full `fd --type f --type d` scan
  over `$HOME`, honoring the exclude rules above.
- Legacy tab-separated caches (`display\tfull`) are read fine; only the full
  path column is used.
- Colours are read once at startup, so a running palette won't live-reload on
  wallpaper change — restart it. DMS (`~/.cache/dms/dms-colors.json`) and
  caelestia (`~/.local/state/caelestia/scheme.json`) schemes are both read;
  see `theme` above to pick a palette instead.
