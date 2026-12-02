#!/bin/bash
# macOS development session; the companion itself is platform-independent.
set -euo pipefail
script_dir="$(cd "$(dirname "$0")" && pwd)"
workspace="$(python3 "$script_dir/internal/settings.py" workspace)"
cd "$workspace"
ROOT="$PWD"
usage() {
  cat <<'HELP'
Usage: scripts/run-game-macos.sh ROM [options]

Start an isolated macOS session with a supported unheadered GBA or SNES ROM.
The matching core and profile are selected by ROM SHA-1.

Options:
  --save FILE         Copy an existing save into the session
  --layout FILE       Use an alternate layout matching the ROM profile
  --expected-profile ID  Require the ROM to match this game
  --replay FILE       Play a RetroArch input replay
  --seconds N         Stop the companion after N seconds (0: no limit)
  --frames N          Stop RetroArch after N frames (0: no limit)
  --port N            RetroArch network command port (default: 55357)
  --game-scale N      Integer window scale (default: 1)
  --discard-session   Delete the session after a successful run
  --export-save FILE  Export the resulting save to a new file
  -h, --help          Show this help

Examples:
  ./scripts/run-game-macos.sh /path/to/game.gba --save /path/to/game.srm
  ./scripts/run-game-macos.sh /path/to/game.sfc --save /path/to/game.srm --game-scale 2

Inputs are copied; the original save is not overwritten. Sessions are preserved
by default; failures are always preserved. Locations are configured in
~/Library/Application Support/Retro Canvas/settings.json.
HELP
}
[ "$#" -gt 0 ] || { usage >&2; exit 1; }
case "$1" in -h|--help) usage; exit 0;; esac
rom="$1"; shift
save= replay= export_save= layout= expected_profile= discard_session=false seconds=0 frames=0 port=55357 game_scale=1
while [ "$#" -gt 0 ]; do
  case "$1" in -h|--help) usage; exit 0;; esac
  if [ "$1" = --discard-session ]; then discard_session=true; shift; continue; fi
  if [ "$1" = --keep-session ]; then discard_session=false; shift; continue; fi
  [ "$#" -ge 2 ] || { usage; exit 1; }
  case "$1" in
    --save) save="$2";;
    --layout) layout="$2";;
    --expected-profile) expected_profile="$2";;
    --export-save) export_save="$2";;
    --replay) replay="$2";;
    --seconds) seconds="$2";;
    --frames) frames="$2";;
    --port) port="$2";;
    --game-scale) game_scale="$2";;
    *) usage; exit 1;;
  esac
  shift 2
done
for number in "$seconds" "$frames" "$port" "$game_scale"; do
  case "$number" in ''|*[!0-9]*) echo 'Limits must be nonnegative integers' >&2; exit 1;; esac
done
[ "$port" -ge 1 ] && [ "$port" -le 65535 ] || { echo 'Invalid port' >&2; exit 1; }
[ "$game_scale" -ge 1 ] && [ "$game_scale" -le 16 ] || { echo 'Game scale must be 1..16' >&2; exit 1; }
retroarch="$(python3 "$script_dir/internal/settings.py" retroarch)"
[ -f "$rom" ] || { echo 'Provide an extracted supported ROM' >&2; exit 1; }
[ -z "$save" ] || [ -f "$save" ] || { echo 'Save not found' >&2; exit 1; }
[ -z "$replay" ] || [ -f "$replay" ] || { echo 'Replay not found' >&2; exit 1; }
if pgrep -x RetroArch >/dev/null || pgrep -x retroarch >/dev/null; then
  echo 'RetroArch is already running; close it before starting an isolated session' >&2; exit 1
fi
sha=$(shasum -a 1 "$rom"); sha=${sha%% *}
case "$sha" in
  ca33f4348c2c05dd330d37b97e2c5a69531dfe87) core=mgba; ext=gba; profile=gba-metroid-fusion;;
  5de8536afe1f0078ee6fe1089f890e8c7aa0a6e8) core=mgba; ext=gba; profile=gba-metroid-zero-mission;;
  c25b145e37456171ada4b0d440bf88a19f4d509f) core=mgba; ext=gba; profile=gba-fire-emblem-sacred-stones
    echo 'Experimental profile: selected-unit data is available, but not all fields and transitions are validated.';;
  da957f0d63d14cb441d215462904c4fa8519c613) core=snes9x; ext=sfc; profile=snes-super-metroid;;
  6b47bb75d16514b6a476aa0c73a683a2a4c18765) core=snes9x; ext=sfc; profile=snes-super-mario-world;;
  *) echo 'ROM SHA1 is not one of the supported retail profiles (no copier header/hacks)' >&2; exit 1;;
esac
if [ -n "$expected_profile" ] && [ "$profile" != "$expected_profile" ]; then
  echo "The selected ROM does not match the selected game ($expected_profile)." >&2; exit 1
fi
if [ -n "$layout" ]; then
  layout=$(python3 - "$layout" "$profile" <<'PYLAYOUT'
import json, pathlib, sys
path = pathlib.Path(sys.argv[1]).resolve(strict=True)
if json.loads(path.read_text()).get('profile') != sys.argv[2]:
    raise SystemExit('Layout profile does not match the selected ROM.')
print(path)
PYLAYOUT
  )
fi
cores="$(python3 "$script_dir/internal/settings.py" retroarch_cores)"
retroarch_core="$cores/${core}_libretro.dylib"
[ -x "$retroarch" ] && [ -f "$retroarch_core" ] || { echo "Install RetroArch and the $core core first" >&2; exit 1; }
bundled_binary="$script_dir/../../bin/retro-canvas"
if [ -x "$bundled_binary" ]; then
  companion_binary="$bundled_binary"
else
  ./scripts/build-macos.sh --app-only
  companion_binary=./build/native/retro-canvas
fi
data_dir="$(python3 "$script_dir/internal/settings.py" test_sessions)"
mkdir -p "$data_dir"
session=$(python3 - "$data_dir" <<'PYSESSION'
from datetime import datetime
import sys, tempfile
stamp = datetime.now().strftime('%Y%m%d-%H%M%S-%f')
print(tempfile.mkdtemp(prefix='session-' + stamp + '-', dir=sys.argv[1]))
PYSESSION
)
rom_copy="$session/$profile.$ext"
save_copy="$session/$profile.srm"
ra_pid=
source_hash_ready=false
cleanup() {
  status=$?
  trap - EXIT INT TERM
  if [ -n "$ra_pid" ]; then
    if kill -0 "$ra_pid" 2>/dev/null; then
      kill -TERM "$ra_pid" 2>/dev/null || true
      wait "$ra_pid" 2>/dev/null || true
    elif ! wait "$ra_pid"; then
      echo 'RetroArch exited with an error.' >&2
      status=1
    fi
  fi
  # RetroArch may create per-core directories even when save sorting is disabled.
  # Remove only empty directories; keep any saved states or other files.
  for core_dir in "$session/Snes9x" "$session/mGBA"; do
    if [ -d "$core_dir" ] && [ ! -L "$core_dir" ]; then rmdir "$core_dir" 2>/dev/null || true; fi
  done
  if [ "$source_hash_ready" = true ]; then
    if ! shasum -a 256 "$save" > "$session/save-source-after.sha256" ||
       ! cmp -s "$session/save-source-before.sha256" "$session/save-source-after.sha256"; then
      echo 'Source save verification failed; preserving session.' >&2
      status=1
    fi
  fi
  if [ "$status" -eq 0 ] && [ -n "$export_save" ]; then
    if ! python3 - "$save_copy" "$export_save" <<'PYEXPORT'
import os, shutil, sys
source, destination = sys.argv[1:]
try:
    with open(source, 'rb') as src:
        fd = os.open(destination, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        try:
            with os.fdopen(fd, 'wb') as dst:
                shutil.copyfileobj(src, dst)
        except BaseException:
            os.unlink(destination)
            raise
except OSError as error:
    print(f'Save export failed: {error}', file=sys.stderr)
    sys.exit(1)
PYEXPORT
    then
      status=1
    else
      echo "Save exported to: $export_save"
    fi
  fi
  if [ "$status" -eq 0 ] && [ "$discard_session" = true ]; then
    if rm -rf -- "$session"; then
      echo 'Session cleaned; temporary progress and captures were discarded unless exported.'
    else
      echo "Could not remove session: $session" >&2
      status=1
    fi
  else
    echo "Session preserved: $session" >&2
    if [ "$status" -ne 0 ]; then
      echo "Inspect logs: $session/retroarch.log and $session/companion.jsonl" >&2
      if [ -f "$session/retroarch.log" ]; then tail -n 20 "$session/retroarch.log" >&2; fi
    fi
  fi
  exit "$status"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
cp "$rom" "$rom_copy"
copied_sha=$(shasum -a 1 "$rom_copy"); copied_sha=${copied_sha%% *}
[ "$copied_sha" = "$sha" ] || { echo 'ROM changed while copying; session cannot start.' >&2; exit 1; }
[ -z "$save" ] || cp "$save" "$save_copy"
[ -z "$replay" ] || cp "$replay" "$session/input.bsv"
printf '%s\n' "$port" > "$session/port.txt"
printf '%s\n' "$profile" > "$session/profile-id.txt"
layout_args=()
if [ -n "$layout" ]; then
  printf '%s\n' "$layout" > "$session/layout-path.txt"
  layout_args=(--layout "$layout")
fi
printf '%s\n' "ROM SHA1: $sha" > "$session/source.txt"
if [ -n "$save" ]; then shasum -a 256 "$save" > "$session/save-source-before.sha256"; source_hash_ready=true; fi
mkdir -p "$session/captures"
cat > "$session/retroarch.cfg" <<CONFIG
network_cmd_enable = "true"
network_cmd_port = "$port"
config_save_on_exit = "false"
savefile_directory = "$session"
savestate_directory = "$session"
system_directory = "$session"
screenshot_directory = "$session/captures"
core_options_path = "$session/core-options.cfg"
savefiles_in_content_dir = "false"
sort_savefiles_enable = "false"
sort_savefiles_by_content_enable = "false"
sort_savestates_enable = "false"
sort_savestates_by_content_enable = "false"
savestate_auto_save = "false"
savestate_auto_load = "false"
pause_nonactive = "false"
video_fullscreen = "false"
video_windowed_fullscreen = "false"
video_window_save_positions = "false"
video_windowed_position_x = "20"
video_windowed_position_y = "80"
menu_show_start_screen = "false"
menu_driver = "rgui"
input_player1_a = "x"
input_player1_b = "z"
input_player1_x = "s"
input_player1_y = "a"
input_player1_start = "enter"
input_player1_select = "rshift"
input_player1_l = "q"
input_player1_r = "w"
CONFIG
# SNES is presented at 4:3, with non-square output pixels. GBA retains its
# native aspect ratio and integer square-pixel scaling.
if [ "$ext" = sfc ]; then
  # A 224-line SNES frame at 4:3 has an approximately 299-pixel display width.
  width=299; height=224
  aspect=0; integer_scale=false
else
  width=240; height=160
  aspect=21; integer_scale=true
fi
cat >> "$session/retroarch.cfg" <<CONFIG
aspect_ratio_index = "$aspect"
video_force_aspect = "true"
video_scale = "$game_scale"
video_scale_integer = "$integer_scale"
video_smooth = "false"
video_shader_enable = "false"
video_filter = ""
video_windowed_position_width = "$((width*game_scale))"
video_windowed_position_height = "$((height*game_scale))"
CONFIG
# Capture the rendered video output, including scaling and enabled shaders.
cat >> "$session/retroarch.cfg" <<CONFIG
video_gpu_screenshot = "true"
screenshots_in_content_dir = "false"
sort_screenshots_by_content_enable = "false"
notification_show_screenshot = "false"
CONFIG
args=(-c "$session/retroarch.cfg" -L "$retroarch_core" "$rom_copy")
[ "$frames" -eq 0 ] || args+=(--max-frames "$frames" --max-frames-ss --max-frames-ss-path "$session/captures/game-final.png")
[ -z "$replay" ] || args+=(--play-replay "$session/input.bsv")
echo "Isolated session: $session"
"$retroarch" "${args[@]}" > "$session/retroarch.log" 2>&1 &
ra_pid=$!
printf '%s\n' "$ra_pid" > "$session/retroarch.pid"
printf '%s %s %s\n' "$width" "$height" "$game_scale" > "$session/game-geometry.txt"
"$companion_binary" --port "$port" --initial-profile "$profile" --seconds "$seconds" ${layout_args[@]+"${layout_args[@]}"} \
  --game-pid "$ra_pid" --game-log "$session/retroarch.log" --game-width "$width" --game-height "$height" --game-scale "$game_scale" \
  --record "$session/companion.jsonl" --capture-dir "$session/captures"
