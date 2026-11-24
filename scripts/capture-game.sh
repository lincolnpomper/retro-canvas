#!/bin/bash
# Ask the running isolated RetroArch session for an unscaled core screenshot.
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
port=$(cat "$session/port.txt")
: "${RETROARCH:=/Applications/RetroArch.app/Contents/MacOS/RetroArch}"
"$RETROARCH" --command "SCREENSHOT;127.0.0.1;$port"
echo "Screenshot requested. Native PNGs: $session/captures"
