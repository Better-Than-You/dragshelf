# caelestia-file-search

A Qt6/QML rewrite of the `file_search/` bash prototype: a fast, launcher-style
file palette for Hyprland/Wayland whose core feature is **native drag-and-drop**
— grab any result and drop it straight into browsers, Dolphin, editors or
terminals.

The legacy bash scripts are kept under `file_search/` and share the same cache
(`~/.cache/fuzzel_file_idx`) and exclude list
(`~/.local/bin/file_search/excluded_dirs.txt`).

## Features

- Instant popup window; the index loads asynchronously in batches so the UI
  never blocks, even on first run while `fd` builds the cache.
- Fuzzy filtering (fzf-style scoring: consecutive runs, path-separator
  bonuses, start-of-string hits), matched against full paths, ranked results.
- Native drag-and-drop out of the list via `text/uri-list` (+ `text/plain`
  fallback so terminals receive a plain absolute path).
- Display formatting identical to the bash/awk prototype: `~` prefix,
  40-char name truncation preserving extensions, 65-char path collapse.
  Rows show the truncated path with the bare filename beneath it.
- Enter opens with `xdg-open`; `Ctrl+Alt+C` copies the absolute path.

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
sudo cmake --install build   # /usr/local/bin, or copy to ~/.local/bin
```

## caelestia shell integration

The shell registers a `file_search` global shortcut + IPC verb (in
`modules/Shortcuts.qml`):

```qml
CustomShortcut {
    name: "file_search"
    description: "Open the file search palette"
    onPressed: root.openFileSearch()
}

IpcHandler {
    function open(): void { root.openFileSearch() }
    target: "file_search"
}
```

so it can be triggered by `caelestia:file_search` from Hyprland's Lua config:

```lua
hl.bind("ALT + Space", hl.dsp.global("caelestia:file_search"))
-- or directly:
hl.bind("ALT + F", hl.dsp.exec_cmd("caelestia-file-search"))
```

Each invocation spawns a fresh instance (same model as fuzzel); it quits on
Escape or after opening a file — deliberately *not* on focus loss, which
`input.follow_mouse = 1` setups would trigger on every stray hover.

## Keybindings (in-app)

| Key         | Action                          |
|-------------|---------------------------------|
| type        | fuzzy filter                    |
| Up / Down   | move selection                  |
| Enter       | open selected file (`xdg-open`) |
| Ctrl+Alt+C  | copy absolute path              |
| Ctrl+R      | drop cache and rebuild index    |
| Escape      | quit                            |
| mouse drag  | native drag-and-drop of the row |

## Notes

- First run (or missing cache) triggers an `fd --type f --type d` scan over
  `$HOME`, honoring exclude rules read from (in priority order):
  1. `$XDG_CONFIG_HOME/caelestia/file_search/excluded_dirs.txt`
  2. `~/.config/caelestia/file_search/excluded_dirs.txt`
  3. legacy `~/.local/bin/file_search/excluded_dirs.txt`

  Blank lines and `#` comments are skipped; entries are raw `fd --exclude`
  globs. The result is written atomically back to the fuzzel cache path,
  staying interoperable with the bash scripts.
- Legacy tab-separated caches (`display\tfull`) are read fine; only the full
  path column is used.
- The window's Wayland app_id is `caelestia-file-search`; a floating/pinned
  Hyprland window rule for that class is recommended (see
  `~/.config/caelestia/hypr-user.lua`).
