# AGENTS.md

Standalone bash scripts for a fuzzel-based file search/launcher on a Wayland desktop (caelestia shell). No build system, no tests, no CI — verify changes with `bash -n <script>` and by running them manually.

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
