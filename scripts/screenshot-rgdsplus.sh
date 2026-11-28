#!/bin/bash
set -euo pipefail

script_dir="$(cd "$(dirname "$0")" && pwd)"
screens="$(python3 "$script_dir/internal/settings.py" screenshots)"
host="$(python3 "$script_dir/internal/settings.py" console_host)"
mkdir -p "$screens"
work=$(mktemp -d "$screens/.screenshot.XXXXXX")
trap 'rm -rf -- "$work"' EXIT

ssh -o BatchMode=yes -o ConnectTimeout=5 "$host" 'sh -s' > "$work/panels.tar" <<'REMOTE'
set -eu
export XDG_RUNTIME_DIR=/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1
if [ ! -S "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY" ]; then
    echo 'The RG DS Plus Wayland session is unavailable.' >&2
    exit 1
fi
work=$(mktemp -d /tmp/rgdsplus-screens.XXXXXX)
trap 'rm -rf -- "$work"' EXIT
grim -s 1 -o DSI-2 "$work/top.png"
grim -s 1 -o DSI-1 "$work/bottom.png"
tar -C "$work" -cf - top.png bottom.png
REMOTE

tar -xf "$work/panels.tar" -C "$work" top.png bottom.png
for panel in top bottom; do
    size=$(sips -g pixelWidth -g pixelHeight "$work/$panel.png" |
        awk '/pixelWidth:/ { w=$2 } /pixelHeight:/ { h=$2 } END { print w "x" h }')
    if [[ "$size" != 1024x768 ]]; then
        printf 'Unexpected %s screen size: %s (expected 1024x768).\n' "$panel" "$size" >&2
        exit 1
    fi
done

prefix="screenshot-$(date +%Y%m%d-%H%M%S)-${work##*.}"
for panel in top bottom; do
    output="$screens/$prefix-$panel.png"
    mv -- "$work/$panel.png" "$output"
    printf '%s\n' "$output"
done
