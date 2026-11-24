#!/bin/bash
# Ask the running isolated RetroArch session for an unscaled core screenshot.
set -euo pipefail
cd "$(dirname "$0")/.."
if [ "$#" -gt 0 ]; then
  session="$1"
else
  [ -f local/runs/latest-session.txt ] || { echo 'No session available. Start a game with ./scripts/test-game.sh before capturing.' >&2; exit 1; }
  session=$(cat local/runs/latest-session.txt)
fi
[ -d "$session" ] && [ -f "$session/port.txt" ] || { echo 'The session has already been cleaned up. Start a new test before capturing.' >&2; exit 1; }
port=$(cat "$session/port.txt")
: "${RETROARCH:=/Applications/RetroArch.app/Contents/MacOS/RetroArch}"
"$RETROARCH" --command "SCREENSHOT;127.0.0.1;$port"
echo "Screenshot requested. Native PNGs: $session"
