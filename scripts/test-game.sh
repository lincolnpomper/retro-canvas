#!/bin/bash
# Local Mac shortcuts using the downloaded test saves.
set -euo pipefail
cd "$(dirname "$0")/.."
[ "$#" -ge 1 ] || { echo 'Usage: scripts/test-game.sh fusion|super-metroid|mario-world' >&2; exit 1; }
game="$1"; shift
case "$game" in
  fusion)
    rom="local/test-roms/metroid-fusion-us.gba"
    save="local/test-saves/metroid-fusion/legato-rey-endgame/test.srm"
    ;;
  super-metroid)
    rom="/Volumes/Liszt/ROMs/snes/Super Metroid (Japan, USA) (En,Ja).sfc"
    save="local/test-saves/super-metroid/shadow-strider-100-percent/test.srm"
    ;;
  mario-world)
    rom="/Volumes/Liszt/ROMs/snes/Super Mario World (U).smc"
    save="local/test-saves/super-mario-world/jon-crooke-96-exits/test.srm"
    ;;
  *) echo 'Choose fusion, super-metroid or mario-world.' >&2; exit 1;;
esac
[ -f "$rom" ] || { echo "Local ROM not found: $rom" >&2; exit 1; }
[ -f "$save" ] || { echo "Test save not found: $save" >&2; exit 1; }
extra=()
[ "$game" != super-metroid ] || extra+=(--pixel-perfect)
exec ./scripts/dev-local.sh "$rom" --save "$save" "${extra[@]}" "$@"
