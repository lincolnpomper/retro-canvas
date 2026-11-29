#!/bin/bash
# Preview saved test sessions; --apply deletes them and their contents.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cli="$root/build/native/retro-canvas-cli"
if [ ! -x "$cli" ]; then
  cli="/Applications/Retro Canvas Command Center.app/Contents/Resources/bin/retro-canvas-cli"
fi
if [ ! -x "$cli" ]; then
  echo 'Build retro-canvas-cli or install Retro Canvas Command Center first.' >&2
  exit 1
fi
exec "$cli" sessions clean "$@"
