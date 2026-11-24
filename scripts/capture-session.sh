#!/bin/bash
# Native RetroArch screenshot plus a fresh PNG-rendered companion snapshot.
set -euo pipefail
cd "$(dirname "$0")/.."
data_dir="${RETRO_CANVAS_DATA_DIR:-$HOME/Documents/Retro-Canvas/testing}"
if [ "$#" -gt 0 ]; then
  session="$1"
else
  session=$(python3 - "$data_dir" <<'PYSESSION'
from pathlib import Path
import re, sys
root = Path(sys.argv[1])
pattern = re.compile(r'session-\d{8}-\d{6}-\d{6}-[a-z0-9_]{8}')
items = sorted(p for p in root.glob('session-*') if pattern.fullmatch(p.name) and p.is_dir() and not p.is_symlink())
print(items[-1] if items else '')
PYSESSION
)
  [ -n "$session" ] || { echo 'No session available. Start a game with ./scripts/test-game-macos.sh before capturing.' >&2; exit 1; }
fi
[ -d "$session" ] && [ -f "$session/port.txt" ] || { echo 'The session has already been cleaned up. Start a new test before capturing.' >&2; exit 1; }
[ -d "$session" ] || { echo 'Session not found' >&2; exit 1; }
port=$(cat "$session/port.txt")
scale_args=()
if [ -f "$session/profile-id.txt" ]; then
  scale_args+=(--initial-profile "$(cat "$session/profile-id.txt")")
fi
if [ -f "$session/retroarch.pid" ] && [ -f "$session/game-geometry.txt" ]; then
  read -r game_width game_height game_scale < "$session/game-geometry.txt"
  scale_args+=(--game-pid "$(cat "$session/retroarch.pid")" --game-log "$session/retroarch.log" --game-width "$game_width" --game-height "$game_height" --game-scale "$game_scale")
fi
./scripts/capture-game.sh "$session"
output=$(mktemp -d "${TMPDIR:-/tmp}/retro-canvas-capture.XXXXXXXX")
cleanup_capture() { rm -rf -- "$output"; }
trap cleanup_capture EXIT
mkdir -p "$session/captures"
./build/native/retro-canvas --port "$port" --seconds 2 ${scale_args[@]+"${scale_args[@]}"} --capture-dir "$output"
stamp=$(python3 -c 'from datetime import datetime; print(datetime.now().strftime("%Y%m%d-%H%M%S-%f"))')
for capture in "$output"/*.png; do
  [ -f "$capture" ] || continue
  name=${capture##*/}
  cp -n "$capture" "$session/captures/${name%.png}-$stamp.png"
done
printf 'Game and panel PNGs: %s\n' "$session/captures"
