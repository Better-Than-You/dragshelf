<p align="center">
  <img src="docs/assets/logo.svg" width="128" alt="DragShelf logo">
</p>

<h1 align="center">DragShelf</h1>

<p align="center">
  <b>Find any file in your home folder, then drag it straight into the app that needs it.</b><br>
  A fast Qt 6 / QML file palette for Wayland, built around native drag-and-drop.
</p>

<p align="center">
  <a href="https://github.com/Better-Than-You/dragshelf/stargazers"><img src="https://img.shields.io/github/stars/Better-Than-You/dragshelf?style=for-the-badge&labelColor=101418&color=cba6f7&logo=github&logoColor=cdd6f4" alt="Stars"></a>
  <a href="https://github.com/Better-Than-You/dragshelf/commits/main"><img src="https://img.shields.io/github/last-commit/Better-Than-You/dragshelf?style=for-the-badge&labelColor=101418&color=89b4fa" alt="Last commit"></a>
  <a href="https://github.com/Better-Than-You/dragshelf"><img src="https://img.shields.io/github/repo-size/Better-Than-You/dragshelf?style=for-the-badge&labelColor=101418&color=a6e3a1" alt="Repo size"></a>
  <br>
  <img src="https://img.shields.io/badge/Qt-6.5%2B-41cd52?style=for-the-badge&labelColor=101418&logo=qt&logoColor=41cd52" alt="Qt 6.5+">
  <img src="https://img.shields.io/badge/C%2B%2B-17-89b4fa?style=for-the-badge&labelColor=101418&logo=cplusplus&logoColor=89b4fa" alt="C++17">
  <img src="https://img.shields.io/badge/Wayland-native%20DnD-f9e2af?style=for-the-badge&labelColor=101418&logo=wayland&logoColor=f9e2af" alt="Wayland">
  <img src="https://img.shields.io/badge/Hyprland%20%C2%B7%20niri-ready-f5c2e7?style=for-the-badge&labelColor=101418&logo=hyprland&logoColor=f5c2e7" alt="Hyprland and niri">
  <br>
  <img src="https://img.shields.io/badge/first%20frame-~100%20ms-cba6f7?style=for-the-badge&labelColor=101418" alt="First frame in about 100 ms">
  <img src="https://img.shields.io/badge/per%20keystroke-~9%20ms-cba6f7?style=for-the-badge&labelColor=101418" alt="About 9 ms per keystroke">
</p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#install">Install</a> ·
  <a href="#usage">Usage</a> ·
  <a href="#configuration">Configuration</a> ·
  <a href="#performance">Performance</a> ·
  <a href="#how-it-works">How it works</a>
</p>

<p align="center">
  <img src="docs/assets/hero.png" width="100%" alt="DragShelf filtering images for 'wall' while wallpaper-dunes.webp is dragged into a browser upload area">
</p>

Press <kbd>Alt</kbd> + <kbd>Space</kbd>, type a few letters, then drag the
row into a browser upload, Dolphin, an editor or a terminal. The drop
carries a real `file://` URI, so the target treats it like a drag from a file
manager. You don't need to open a file picker or paste a path.

DragShelf replaces an earlier fuzzel + bash prototype. It keeps the same
`fd`-built index and adds a native UI, ranking, category filters and
background refreshes.

## Features

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>Native drag-and-drop</h3>
      Rows are real Wayland DnD sources offering <code>text/uri-list</code>,
      plus <code>text/plain</code> so terminals receive a plain absolute path.
      The palette closes as soon as the drop lands.
    </td>
    <td width="50%" valign="top">
      <h3>Recent files first</h3>
      With an empty query the list is ordered by modification time, newest
      first. Build output, caches, logs and hidden folders (except
      <code>~/.config</code>) are pushed down so they don't crowd the top.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <h3>Filename-aware fuzzy search</h3>
      fzf-style scoring. Exact, prefix and substring hits on the
      <em>filename</em> rank above path matches, and recency breaks ties
      within a tier. The matched characters are highlighted.
    </td>
    <td valign="top">
      <h3>Category filters</h3>
      <code>:i</code> images, <code>:v</code> videos, <code>:d</code>
      documents, <code>:/</code> folders, <code>:f</code> files. The prefix
      turns into a chip in the search field, and all the keys can be changed.
    </td>
  </tr>
  <tr>
    <td valign="top">
      <h3>Opens files correctly</h3>
      <kbd>Enter</kbd> uses your default app. Terminal-only editors such as
      micro and nano are started inside a terminal. <kbd>Shift</kbd>+<kbd>Enter</kbd>
      shows the file in your file manager.
    </td>
    <td valign="top">
      <h3>Follows your shell's colours</h3>
      Picks up the wallpaper colours from DMS (niri) or caelestia
      (Hyprland). Catppuccin Mocha, Nord and Gruvbox are bundled, and you can
      add your own palette.
    </td>
  </tr>
</table>

### Recent files and prefix filters

<p align="center">
  <img src="docs/assets/palette-recent.png" width="49%" alt="Empty query: newest files first, each with a type chip, age and size">
  <img src="docs/assets/filter-images.png" width="49%" alt="Images filter chip with the query 'wall'">
</p>
<p align="center">
  <img src="docs/assets/filter-videos.png" width="49%" alt="Videos filter chip with the query 'rec'">
  <img src="docs/assets/filter-folders.png" width="49%" alt="Folders filter chip with the query 'proj'">
</p>

Each row shows the filename with your match highlighted, the folder it lives
in (relative to `~`), a colour-coded type chip, how long ago it was modified,
and its size. The folder button on the right opens its location.

### Themes

<table>
  <tr>
    <td align="center"><img src="docs/assets/theme-catppuccin-mocha.png" alt="Catppuccin Mocha theme"><br><code>catppuccin-mocha</code></td>
    <td align="center"><img src="docs/assets/theme-nord.png" alt="Nord theme"><br><code>nord</code></td>
  </tr>
  <tr>
    <td align="center"><img src="docs/assets/theme-gruvbox-dark.png" alt="Gruvbox Dark theme"><br><code>gruvbox-dark</code></td>
    <td align="center"><img src="docs/assets/theme-default.png" alt="Built-in default theme"><br><code>default</code></td>
  </tr>
</table>

> [!TIP]
> With `"theme": "auto"` (the default) you won't see any of these exactly:
> DragShelf uses the colours your shell generated from your current
> wallpaper.

## Install

### Prebuilt binary (Arch Linux, x86-64)

```sh
sudo pacman -S --needed qt6-base qt6-declarative fd
curl -LO https://github.com/Better-Than-You/dragshelf/releases/latest/download/dragshelf-arch-x86_64.tar.gz
tar -xzf dragshelf-arch-x86_64.tar.gz
install -Dm755 dragshelf ~/.local/bin/dragshelf
```

The binary is built against current Arch packages, so update your system
first. Checksums are on the [releases page](https://github.com/Better-Than-You/dragshelf/releases).
On other distros, build from source.

### Build from source

You need Qt 6.5 or newer, CMake, a C++17 compiler and `fd`. On Arch:

```sh
sudo pacman -S --needed base-devel git cmake qt6-base qt6-declarative fd
git clone https://github.com/Better-Than-You/dragshelf.git
cd dragshelf
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
install -Dm755 build/dragshelf ~/.local/bin/dragshelf   # or: sudo cmake --install build
```

To update, run `git pull`, then the last three commands again.

### Optional: faster scans

Install [`bfd`](https://github.com/anomalyco/blood) (`bfd-bin` in the AUR) for
faster scans with less memory. DragShelf uses it when it is on `PATH` and
falls back to `fd` if it is missing or fails.

`wl-clipboard` is **not** needed, because the clipboard goes through Qt. If the
`caelestia` CLI is installed, DragShelf uses it for toasts. You don't need a
`.desktop` file: the QML, fonts and themes are compiled into the binary, so
it runs from any location.

### Bind it to a key

Hyprland (`~/.config/caelestia/hypr-user.lua`):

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

The Wayland app_id is `dragshelf`; use it in floating or pinned window rules.

> [!NOTE]
> Only one palette runs at a time. Launching it again raises the open
> window (best-effort on Wayland). DragShelf deliberately does **not** close
> on focus loss: with `input.follow_mouse = 1`, any stray hover would close it
> and cancel a drag halfway through.

## Usage

| Key | Action |
|---|---|
| *type* | fuzzy filter |
| <kbd>:</kbd> + key | category filter (`:i` `:v` `:d` `:/` `:f`) |
| <kbd>↑</kbd> / <kbd>↓</kbd> | move selection |
| <kbd>Enter</kbd> | open with the default app |
| <kbd>Shift</kbd> + <kbd>Enter</kbd> | open containing folder |
| <kbd>Ctrl</kbd> + <kbd>Alt</kbd> + <kbd>C</kbd> | copy absolute path |
| <kbd>Ctrl</kbd> + <kbd>R</kbd> | drop the cache and rebuild the index |
| <kbd>Backspace</kbd> on an empty filtered query | remove the category chip |
| <kbd>Esc</kbd> | remove the category chip, then quit |
| mouse drag | drag the file into another app |

The palette closes after it opens a file, reveals a folder or finishes a
drag. The folder icon at the end of each row does the same as
<kbd>Shift</kbd>+<kbd>Enter</kbd>: files open their parent folder, folders
open themselves. The file manager is the `inode/directory` default from
`xdg-mime`, falling back to `gio open` or `xdg-open`.

### Command line

```sh
dragshelf                  # open the palette
dragshelf --verbose        # log DnD, theme and timing info to stderr
dragshelf --rebuild-index  # rebuild the cache without a window (safe from a timer)
```

### Demo sandbox

To record a demo without showing your own files, set `DRAGSHELF_HOME`. DragShelf
then indexes that folder and keeps its config and cache inside it. The apps it
opens still use your real home.

```sh
demo/setup.py              # fake home (~23k entries) in /home/you or ~/dragshelf-demo
demo/demo-mode on          # Alt+Space now opens the sandbox (wrapper in ~/.local/bin)
demo/demo-mode off         # back to your real files
```

## Configuration

Everything lives in `~/.config/dragshelf/` (or `$XDG_CONFIG_HOME/dragshelf/`).
Both files are created with defaults on first run, and missing or invalid
values fall back to those defaults.

<details>
<summary><b><code>config.json</code></b>: refresh, transparency, theme and filter keys</summary>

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

A template to copy is in [`config.json.example`](config.json.example).

| Key | Meaning |
|---|---|
| `auto_update` | Refresh the index once the cache is older than the interval. `false` rebuilds only when the cache is missing or on <kbd>Ctrl</kbd>+<kbd>R</kbd>. |
| `auto_update_interval_minutes` | Maximum cache age before a background refresh, clamped to 1 minute … 7 days. |
| `transparency.enabled` | `true` makes the palette translucent; `false` keeps it opaque. |
| `transparency.base` | Surface opacity, `0.0`–`1.0`. If the whole `transparency` block is missing, DragShelf uses caelestia's `appearance.transparency`, and stays opaque if that is missing too. Read at startup. |
| `theme` | `"auto"` follows DMS or caelestia (DMS first on niri). `"default"` uses the built-in colours. Any other value is a palette name: `catppuccin-mocha`, `gruvbox-dark` and `nord` are bundled, and `~/.config/dragshelf/themes/<name>.json` can add or override palettes. An unknown name logs a warning and uses the defaults. |
| `prefix` | The character that starts a category filter (default `:`). |
| `files` `folder` `images` `videos` `documents` | The single key typed after `prefix` for each category. `""` disables that category. A nested `"prefixes": { … }` object also works. |

Once you type a valid prefix, the `:i`-style token disappears from the field
and a category chip takes its place. An unknown prefix such as `:x` clears the
field.

</details>

<details>
<summary><b><code>excluded_dirs.txt</code></b>: folders to leave out of the index</summary>

One `--exclude` glob (`fd` syntax) per line. Blank lines and `#` comments are ignored.

```
node_modules
target
.git
.cache
development
```

On first run this file is seeded from the old locations
(`~/.config/caelestia/file_search/excluded_dirs.txt`, then
`~/.local/bin/file_search/excluded_dirs.txt`), so existing exclude rules carry
over.

</details>

<details>
<summary><b>Cache, refreshes and colours</b></summary>

- The cache is at `~/.cache/dragshelf/index` (or `$XDG_CACHE_HOME/dragshelf/index`).
  The first run, or a run with no cache, scans `$HOME` with
  `bfd` or `fd` (`--type f --type d`) using your exclude rules.
- A refresh never makes you wait. DragShelf loads the existing cache straight
  away and starts `dragshelf --rebuild-index` in the background; the next
  launch uses the new index.
- A legacy `~/.cache/fuzzel_file_idx` is migrated automatically, and old
  tab-separated caches are still read.
- Colours are read once at startup, so restart the palette after changing
  your wallpaper. Fonts, padding and rounding follow caelestia's
  `shell.json`.

</details>

## Performance

Fast startup and typing are a main design goal. These numbers come from
`--verbose` timing logs on a **12th-gen Intel Core i3-1215U** laptop (Qt
6.12), using a real 23,388-entry index:

| Stage | Time |
|---|---|
| Launch → first frame painted | **~100 ms** (91–118 ms) |
| Load and rank the 23k-entry cache | **~22 ms** (11 ms read, 8 ms stat) |
| Filter per keystroke, all files | **9.2 ms** median · 14 ms p95 |
| Filter per keystroke, inside a category | **3.3 ms** median · 8 ms p95 |
| Headless `--rebuild-index` | **0.13 s** |

<sub>Filter timings cover 78 typed queries (<code>readme</code>,
<code>main.cpp</code>, <code>config</code>, <code>screenshot</code>,
<code>:iwall</code>, <code>:/down</code>), each prefix timed separately.
Measured on 2026-12-19.</sub>

Where the time savings come from:

- File times come from raw `::stat` calls run in parallel. `QFileInfo::lastModified()`
  made loading about 4× slower because of a global lock.
- Filtering runs on worker threads over a read-only snapshot, with no locks.
  When you type again, the previous search is cancelled.
- Row text (highlighting, age, size, type) is only computed for rows on screen.
- Typing is debounced for one frame (16 ms) and no longer.

## How it works

```mermaid
flowchart LR
    key(["Alt + Space"]) --> app["dragshelf"]
    app -->|"cache on disk"| load["Load + rank<br/>(parallel stat)"]
    load --> snap[("Read-only<br/>snapshot")]
    snap --> filter["Filter threads<br/>(fzf-style score + recency)"]
    filter --> ui["QML list<br/>(M3 theme)"]
    ui -->|"drag"| target["Browser / file manager / editor / terminal"]
    ui -->|"Enter"| open["Default app via xdg-mime"]
    app -.->|"cache too old"| bg["dragshelf --rebuild-index<br/>(bfd or fd, in the background)"]
    bg -.->|"next launch"| load
```

<details>
<summary><b>Project layout</b></summary>

```
src/
  main.cpp             single-instance lock, fonts, QML engine, headless --rebuild-index
  fileindexmodel.cpp   index loading, ranking, filtering, open/reveal/copy
  theme.cpp            colour sources: DMS, caelestia, bundled and user palettes
qml/
  Main.qml             the palette window
  M3.qml               Material 3 colour, type, shape and motion tokens
  components/          SearchField, KeyCap, MaterialIcon, StyledRect, StyledText
themes/                bundled palettes (compiled into the binary)
docs/                  UI design notes and README images
```

About 2,400 lines of C++ and 1,200 lines of QML. One self-contained binary.

</details>

Contributor and design notes are in [`AGENTS.md`](AGENTS.md) and
[`docs/ui-design.md`](docs/ui-design.md).

## License

DragShelf is released under the [MIT License](LICENSE). The bundled Google
fonts keep their own licenses: Google Sans Flex uses the
[SIL Open Font License 1.1](https://openfontlicense.org), and Material Symbols
uses the [Apache License 2.0](https://github.com/google/material-design-icons/blob/master/LICENSE).

---

<p align="center">
  <sub>Made for Hyprland and niri on Arch Linux.</sub>
</p>
