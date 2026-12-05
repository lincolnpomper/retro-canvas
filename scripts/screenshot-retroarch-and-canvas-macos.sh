#!/bin/bash
# Capture an existing Mac game session using the native CLI.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
if [ "$#" -gt 1 ]; then echo "Usage: $0 [SESSION_DIR]" >&2; exit 2; fi
cli="$root/bin/retro-canvas-cli"
if [ ! -x "$cli" ]; then cli="$root/build/native/retro-canvas-cli"; fi
if [ ! -x "$cli" ] || [ ! -x "$(dirname "$cli")/screenshot-logical-size" ]; then
  cli="$root/build/command-center/Retro Canvas Command Center.app/Contents/Resources/bin/retro-canvas-cli"
fi
if [ ! -x "$cli" ] || [ ! -x "$(dirname "$cli")/screenshot-logical-size" ]; then
  cli="/Applications/Retro Canvas Command Center.app/Contents/Resources/bin/retro-canvas-cli"
fi
if [ ! -x "$cli" ] || [ ! -x "$(dirname "$cli")/screenshot-logical-size" ]; then
  echo 'Build the Mac tools or install Retro Canvas Command Center first.' >&2; exit 1
fi
args=(capture mac)
if [ "$#" -eq 1 ]; then args+=(--session "$1"); fi
exec "$cli" "${args[@]}"
