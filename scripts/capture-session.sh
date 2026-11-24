#!/bin/bash
# Native RetroArch screenshot plus a fresh PNG-rendered companion snapshot.
set -euo pipefail
cd "$(dirname "$0")/.."
if [ "$#" -gt 0 ]; then
  session="$1"
else
  [ -f local/runs/latest-session.txt ] || { echo 'No session available. Start a game with ./scripts/test-game.sh before capturing.' >&2; exit 1; }
  session=$(cat local/runs/latest-session.txt)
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
output=$(mktemp -d "$session/panel-XXXXXXXX")
./build/native/retro-canvas --port "$port" --seconds 2 "${scale_args[@]}" \
  --record "$output/values.jsonl" --capture-dir "$output"
for bmp in "$output"/*.bmp; do
  [ -f "$bmp" ] || continue
  sips -s format png "$bmp" --out "${bmp%.bmp}.png" >/dev/null
done
printf 'Panel PNGs and samples: %s\nNative game PNGs: %s\n' "$output" "$session"
