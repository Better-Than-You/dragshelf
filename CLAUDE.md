# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

AGENTS.md is the authoritative project guide (architecture, DnD pitfalls,
window lifecycle, theming, packaging). It is imported here; keep new
project knowledge there, not duplicated in this file.

In git do not credit CLAUDE, including in the commits.

@AGENTS.md

## Quick commands

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build   # build
QT_QPA_PLATFORM=offscreen QT_FORCE_STDERR_LOGGING=1 timeout 5 ./build/dragshelf --verbose  # smoke test
./build/dragshelf --rebuild-index; echo $?                          # must print 0
install -Dm755 build/dragshelf ~/.local/bin/dragshelf               # install for the Hypr bind
```

- `tests/index-backend.sh` covers the scan fallback; CI runs it. There are no
  other tests. "Verified" means: it passes, the build succeeds with no new
  warnings, the offscreen run prints no `qml:` errors before `timeout` kills it
  (exit 124 is expected), and `--rebuild-index` exits 0.
- Adding a QML file or asset: register it in `CMakeLists.txt`
  (`qt_add_qml_module` `QML_FILES` / `RESOURCES`) or it won't be in the binary.
- Drag-and-drop, focus and window behaviour cannot be verified headlessly; say
  so and ask the user to test in their Hyprland session.
- User-facing behaviour changes (keys, config keys, CLI flags) also need
  README.md updated; internal design changes go in AGENTS.md.

## Subagents (`.claude/agents/`)

Haiku agents for routine labour; diagnosis and design stay with the main
session. Give them precise instructions (file, line, intended change).

- `build-verifier` — build + headless smoke test + rebuild-index, reports pass/fail.
- `bug-fixer` — applies a small, already-diagnosed fix, then build-verifies.
- `qml-tweaker` — small QML/UI edits (spacing, colours via `M3`, text, icons).
- `docs-sync` — updates README.md/AGENTS.md to match a described code change.
