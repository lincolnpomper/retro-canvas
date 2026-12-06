#!/bin/bash
# Capture both RG DS Plus displays using the native CLI.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
cli="$root/bin/retro-canvas-cli"
if [ ! -x "$cli" ]; then cli="$root/build/native/retro-canvas-cli"; fi
if [ ! -x "$cli" ]; then cli="/Applications/Retro Canvas Command Center.app/Contents/Resources/bin/retro-canvas-cli"; fi
if [ ! -x "$cli" ]; then echo 'Build retro-canvas-cli or install Retro Canvas Command Center first.' >&2; exit 1; fi
if [ "$#" -ne 0 ]; then echo "Usage: $0" >&2; exit 2; fi
exec "$cli" capture console
