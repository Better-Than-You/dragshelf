#!/usr/bin/env bash
# Checks the bfd -> fd fallback through both scan paths: --rebuild-index and
# the palette's own first-run scan (offscreen). Everything runs in temporary
# homes with fake bfd programs; the real index and config are never touched.
# Usage: tests/index-backend.sh [path/to/dragshelf]
set -uo pipefail

bin=$(realpath "${1:-build/dragshelf}")
fd=$(command -v fd) || { echo "fd is required"; exit 1; }
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export QT_FORCE_STDERR_LOGGING=1 QT_QPA_PLATFORM=offscreen

# check CASE EXPECTED_PROGRAM MODE   (EXPECTED_PROGRAM "none": the scan must fail)
check() {
    local name=$1 expected=$2 mode=$3
    local dir="$work/$1-$3"
    local home="$dir/home" path="$dir/bin" log="$dir/log" status=0 problem=""
    mkdir -p "$home/docs/sub dir" "$home/skipped" "$home/.config/dragshelf" "$path" "$dir/run"
    chmod 700 "$dir/run"
    touch "$home/docs/a.txt" "$home/docs/sub dir/ü.png" "$home/skipped/no.txt"
    echo skipped > "$home/.config/dragshelf/excluded_dirs.txt"
    [ "$name" = neither ] || ln -s "$fd" "$path/fd"
    case $name in
        normal)   printf '#!/bin/sh\nexec "%s" "$@"\n' "$fd" ;;
        fails)    printf '#!/bin/sh\nexit 3\n' ;;
        midway)   printf '#!/bin/sh\necho "%s"\nprintf "%s"\nexit 3\n' "$home/docs/a.txt" "$home/do" ;;
        junk)     printf '\177ELF\001\002\003junk' ;;
        nointerp) printf '#!/nonexistent/interpreter\n' ;;
        bothfail) printf '#!/bin/sh\nexit 3\n' ;;
    esac > "$dir/bfd"
    if [ "$name" != missing ] && [ "$name" != neither ]; then
        install -m755 "$dir/bfd" "$path/bfd"
    fi
    if [ "$name" = bothfail ]; then
        rm "$path/fd"
        install -m755 "$dir/bfd" "$path/fd"
    fi

    local index="$home/.cache/dragshelf/index"
    local -a run=(env PATH="$path" DRAGSHELF_HOME="$home" XDG_RUNTIME_DIR="$dir/run")
    if [ "$mode" = headless ]; then
        "${run[@]}" "$bin" --rebuild-index --verbose > "$log" 2>&1 || status=$?
        if [ "$expected" = none ]; then
            [ "$status" = 1 ] || problem="exit $status, expected 1"
        else
            [ "$status" = 0 ] || problem="exit $status, expected 0"
        fi
    else
        # The palette runs until it is killed; 124 is timeout's exit code.
        timeout 5 "${run[@]}" "$bin" --verbose > "$log" 2>&1 || status=$?
        [ "$status" = 124 ] || problem="exit $status, expected 124"
        # Plain "qml:" lines are the app's own debug output; errors carry a location.
        if grep -qE '\.qml:[0-9]+|TypeError|ReferenceError|self-check: FAILED' "$log"; then
            problem="${problem:-QML errors}"
        fi
        # The "Indexing…" indicator must have cleared.
        [ "$(grep 'index: rebuilding' "$log" | tail -1)" = "index: rebuilding false" ] \
            || problem="${problem:-still rebuilding}"
    fi

    if [ "$expected" = none ]; then
        [ ! -e "$index" ] || problem="${problem:-an index was written}"
    else
        grep -q "scanned with \"$path/$expected\"" "$log" || problem="${problem:-$expected did not run}"
        # fd skips hidden files by default, so .config is not listed.
        printf '%s\n' "$home/docs/" "$home/docs/a.txt" "$home/docs/sub dir/" "$home/docs/sub dir/ü.png" \
            | LC_ALL=C sort > "$dir/want"
        LC_ALL=C sort "$index" 2>/dev/null | diff "$dir/want" - > "$dir/diff" \
            || problem="${problem:-wrong index}"
    fi

    if [ -n "$problem" ]; then
        echo "FAIL $name ($mode): $problem"
        cat "$log" "$dir/diff" 2>/dev/null
        return 1
    fi
    echo "ok   $name ($mode)"
}

pids=()
for mode in headless palette; do
    check normal   bfd  "$mode" & pids+=($!)
    check missing  fd   "$mode" & pids+=($!)
    check fails    fd   "$mode" & pids+=($!)
    check midway   fd   "$mode" & pids+=($!)
    check junk     fd   "$mode" & pids+=($!)
    check nointerp fd   "$mode" & pids+=($!)
    check bothfail none "$mode" & pids+=($!)
    check neither  none "$mode" & pids+=($!)
done
failed=0
for pid in "${pids[@]}"; do
    wait "$pid" || failed=1
done
exit "$failed"
