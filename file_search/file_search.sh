#!/usr/bin/env bash

export LC_CTYPE="en_US.UTF-8"
MAX_DIR_LEN=65
MAX_NAME_LEN=40
CACHE_FILE="$HOME/.cache/fuzzel_file_idx"
EXCLUDE_FILE="$HOME/.local/bin/file_search/excluded_dirs.txt"

if [ "$(tail -n 2 ~/.config/fuzzel/fuzzel.ini 2>/dev/null)" != $'[key-bindings]\ncustom-1=Control+Mod1+c' ]; then
    echo -e "\n[key-bindings]\ncustom-1=Control+Mod1+c" >> ~/.config/fuzzel/fuzzel.ini
fi

# Build dynamic exclude arguments for fd
FD_EXCLUDES=()
if [[ -f "$EXCLUDE_FILE" ]]; then
    while IFS= read -r line || [[ -n "$line" ]]; do
        # Trim whitespace
        line=$(echo "$line" | xargs)
        # Skip empty lines and comments
        if [[ -n "$line" && ! "$line" =~ ^# ]]; then
            FD_EXCLUDES+=(--exclude "$line")
        fi
    done < "$EXCLUDE_FILE"
fi

# Generator function: formats entries once into cache
build_cache() {
    fd --type f --type d "${FD_EXCLUDES[@]}" . "$HOME" 2>/dev/null | sort -u | awk \
        -v home="$HOME" \
        -v h_len="${#HOME}" \
        -v max_len="$MAX_DIR_LEN" \
        -v max_name_len="$MAX_NAME_LEN" '
    NF {
        full_path = $0
        display_path = full_path
        
        if (substr(display_path, 1, h_len) == home) {
            display_path = "~" substr(display_path, h_len + 1)
        }
        
        n = split(display_path, parts, "/")
        
        for (i = 1; i <= n; i++) {
            item = parts[i]
            if (length(item) > max_name_len) {
                dot_idx = match(item, /\.[^.]+$/)
                if (dot_idx > 1) {
                    ext = substr(item, dot_idx)
                    stem = substr(item, 1, dot_idx - 1)
                    avail_len = max_name_len - length(ext) - 3
                    if (avail_len > 1) {
                        parts[i] = substr(stem, 1, avail_len) "..." ext
                    } else {
                        parts[i] = substr(item, 1, max_name_len - 3) "..."
                    }
                } else {
                    parts[i] = substr(item, 1, max_name_len - 3) "..."
                }
            }
        }
        
        reconstructed = parts[1]
        for (i = 2; i <= n; i++) {
            reconstructed = reconstructed "/" parts[i]
        }
        
        if (length(reconstructed) > max_len) {
            if (n >= 4) {
                short_display = parts[1] "/.../" parts[n-1] "/" parts[n]
            } else if (n == 3) {
                short_display = parts[1] "/.../" parts[n]
            } else {
                short_display = reconstructed
            }
        } else {
            short_display = reconstructed
        }
        
        print short_display "\t" full_path
    }' > "$CACHE_FILE"
}

if [ ! -f "$CACHE_FILE" ]; then
    build_cache
fi

START_TIME=$(date +%s%3N)

SELECTION_LINE=$(fuzzel --dmenu --with-nth=1 < "$CACHE_FILE")
EXIT_CODE=$?

END_TIME=$(date +%s%3N)
echo "Startup processing time: $((END_TIME - START_TIME)) ms" >&2

if [ -z "$SELECTION_LINE" ]; then
    exit 0
fi

FULL_PATH="${SELECTION_LINE#*$'\t'}"

if [ -z "$FULL_PATH" ]; then
    exit 0
fi

case $EXIT_CODE in
    0)
        xdg-open "$FULL_PATH"
        ;;
    10)
        if command -v wl-copy &> /dev/null; then
            echo -n "$FULL_PATH" | wl-copy
            caelestia shell toaster success "System" "Copied path to clipboard" "check_circle"        
        else
            caelestia shell toaster error "System" "Error: wl-copy is missing" "error"
        fi
        ;;
    *)
        exit 0
        ;;
esac
