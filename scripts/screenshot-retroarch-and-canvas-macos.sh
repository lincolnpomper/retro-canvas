#!/bin/bash
# Capture the running local RetroArch session and a fresh Retro Canvas snapshot.
set -euo pipefail
script_dir="$(cd "$(dirname "$0")" && pwd)"
workspace="$(python3 "$script_dir/internal/settings.py" workspace)"
cd "$workspace"
data_dir="$(python3 "$script_dir/internal/settings.py" test_sessions)"
screens="$(python3 "$script_dir/internal/settings.py" screenshots)"
if [ "$#" -gt 1 ]; then echo "Usage: $0 [SESSION_DIR]" >&2; exit 2; fi
if [ "$#" -eq 1 ]; then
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
  [ -n "$session" ] || { echo 'No session available. Start a game with ./scripts/run-game-macos.sh before capturing.' >&2; exit 1; }
fi
[ -d "$session" ] && [ -f "$session/port.txt" ] || { echo 'Session unavailable or missing port.txt.' >&2; exit 1; }
[ -d "$session/captures" ] || { echo 'Session capture directory not found.' >&2; exit 1; }
port=$(cat "$session/port.txt")
scale_args=()
if [ -f "$session/profile-id.txt" ]; then
  scale_args+=(--initial-profile "$(cat "$session/profile-id.txt")")
fi
if [ -f "$session/layout-path.txt" ]; then
  scale_args+=(--layout "$(cat "$session/layout-path.txt")")
fi
if [ -f "$session/retroarch.pid" ] && [ -f "$session/game-geometry.txt" ]; then
  read -r game_width game_height game_scale < "$session/game-geometry.txt"
  scale_args+=(--game-scale "$game_scale" --game-pid "$(cat "$session/retroarch.pid")" --game-log "$session/retroarch.log" --game-width "$game_width" --game-height "$game_height" --game-scale "$game_scale")
fi
mkdir -p "$screens"
work=$(mktemp -d "$screens/.screenshot.XXXXXX")
trap 'rm -rf -- "$work"' EXIT
python3 - "$session/captures" "$work/before.json" <<'PYBEFORE'
from pathlib import Path
import json, sys
folder = Path(sys.argv[1])
Path(sys.argv[2]).write_text(json.dumps({p.name: [p.stat().st_mtime_ns, p.stat().st_size] for p in folder.glob('*.png') if p.is_file()}))
PYBEFORE
retroarch="$(python3 "$script_dir/internal/settings.py" retroarch)"
"$retroarch" --command "SCREENSHOT;127.0.0.1;$port"
bundled_binary="$script_dir/../../bin/retro-canvas"
if [ -x "$bundled_binary" ]; then companion_binary="$bundled_binary"; else companion_binary=./build/native/retro-canvas; fi
"$companion_binary" --port "$port" --seconds 2 ${scale_args[@]+"${scale_args[@]}"} --capture-dir "$work/panel"
python3 - "$session/captures" "$work/before.json" "$work/top.png" "$work/panel" "$work/bottom.png" <<'PYCOPY'
from pathlib import Path
import json, shutil, sys, time
folder, before_path, top, panel, bottom = map(Path, sys.argv[1:])
before = json.loads(before_path.read_text())
deadline = time.monotonic() + 10
while True:
    candidates = []
    for p in folder.glob('*.png'):
        try:
            stat = p.stat()
            if p.is_file() and [stat.st_mtime_ns, stat.st_size] != before.get(p.name):
                candidates.append((stat.st_mtime_ns, p))
        except FileNotFoundError:
            pass
    if candidates:
        game = max(candidates)[1]
        break
    if time.monotonic() >= deadline:
        raise SystemExit('RetroArch did not produce a new screenshot; check that the session is running.')
    time.sleep(0.1)
panels = list(panel.glob('*.png'))
if not panels:
    raise SystemExit('Retro Canvas did not produce a panel screenshot.')
shutil.copy2(game, top)
shutil.copy2(max(panels, key=lambda p: p.stat().st_mtime_ns), bottom)
PYCOPY
# Normalize Retina backing pixels to logical display pixels while retaining the
# emulator's integer game scale. Panel and game can have different base sizes.
[ -f "$session/game-geometry.txt" ] || { echo 'Session has no game geometry; cannot determine the screenshot scale.' >&2; exit 1; }
read -r game_width game_height game_scale < "$session/game-geometry.txt"
python3 - "$work/top.png" "$work/bottom.png" "$session/retroarch.log" "$game_width" "$game_height" "$game_scale" "$work/sizes.txt" <<'PYSIZE'
from pathlib import Path
import math, re, struct, sys

def dimensions(path):
    with open(path, 'rb') as stream:
        header = stream.read(24)
    if len(header) != 24 or header[:8] != b'\x89PNG\r\n\x1a\n' or header[12:16] != b'IHDR':
        raise ValueError(f'Invalid PNG: {path}')
    return struct.unpack('>II', header[16:24])

top, bottom, log, game_width, game_height, game_scale, output = sys.argv[1:]
game_width, game_height, game_scale = map(int, (game_width, game_height, game_scale))
try:
    text = Path(log).read_text(errors='replace')
except FileNotFoundError:
    text = ''
entries = re.findall(r'Created \d+ swapchain images with size \((\d+), (\d+)\) and contents scale ([\d.]+)', text)
if entries:
    width, height, backing = map(float, entries[-1])
    if backing > 0 and math.isfinite(backing):
        game_scale = max(1, min(16, math.floor(min(width / backing / game_width, height / backing / game_height) + 0.001)))
else:
    backing = None
panel_width, panel_height = dimensions(bottom)
logical_width, logical_height = 320 * game_scale, 240 * game_scale
panel_backing = panel_width / logical_width
if panel_backing < 1 or abs(panel_height / logical_height - panel_backing) > 0.01:
    raise SystemExit('Cannot determine Canvas display density from the session and capture dimensions.')
if backing is None:
    backing = panel_backing
    print('RetroArch display density not recorded; assuming it matches the Canvas display.', file=sys.stderr)
top_width, top_height = dimensions(top)
top_logical = (round(top_width / backing), round(top_height / backing))
if min(*top_logical, logical_width, logical_height) < 1:
    raise SystemExit('Invalid logical screenshot dimensions.')
Path(output).write_text(f'{top_logical[0]} {top_logical[1]} {logical_width} {logical_height}\n')
PYSIZE
read -r top_width top_height bottom_width bottom_height < "$work/sizes.txt"
swift scripts/internal/screenshot-logical-size.swift "$work/top.png" "$work/top-logical.png" "$top_width" "$top_height"
swift scripts/internal/screenshot-logical-size.swift "$work/bottom.png" "$work/bottom-logical.png" "$bottom_width" "$bottom_height"
mv "$work/top-logical.png" "$work/top.png"
mv "$work/bottom-logical.png" "$work/bottom.png"
prefix="screenshot-$(date +%Y%m%d-%H%M%S)-${work##*.}"
for panel in top bottom; do
  output="$screens/$prefix-$panel.png"
  mv -- "$work/$panel.png" "$output"
  printf '%s\n' "$output"
done
