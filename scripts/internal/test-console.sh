#!/bin/bash
# Isolated RG DS Plus test, also callable from a standalone EmulationStation Port.
set -euo pipefail
. /etc/profile >/dev/null 2>&1
ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
mkdir -p "$ROOT/runs"
exec > >(tee -a "$ROOT/runs/launcher.log") 2>&1
printf '\n[%s] Starting console launcher (pid %s)\n' "$(date -u '+%Y-%m-%dT%H:%M:%SZ')" "$$"
trap 'code=$?; printf "ERROR: launcher command failed (exit %s, line %s): %s\n" "$code" "$LINENO" "$BASH_COMMAND" >&2' ERR
rom='/storage/roms/snes/Super Metroid (Japan, USA) (En,Ja).sfc'
save="$ROOT/test-input/super-metroid.srm"
seconds=0
port=55367
launch_config=
profile=snes-super-metroid
core=/usr/lib/libretro/snes9x_libretro.so
ext=sfc
while [ "$#" -gt 0 ]; do
  [ "$#" -ge 2 ] || { echo 'Usage: test-console.sh [--rom FILE] [--save FILE] [--seconds N] [--port N]' >&2; exit 2; }
  case "$1" in
    --rom) rom="$2";; --save) save="$2";; --seconds) seconds="$2";; --port) port="$2";; --launch-config) launch_config="$2";;
    *) echo "Unknown option: $1" >&2; exit 2;;
  esac
  shift 2
done
if [ -n "$launch_config" ]; then
  mapfile -t settings < <(python3 -c 'import json,sys; j=json.load(open(sys.argv[1])); print(j["rom"]);print(j.get("save") or "");print(j["profile"]);print(j["core"]);print(j["ext"])' "$launch_config")
  [ "${#settings[@]}" -eq 5 ] || { echo 'Invalid launch config' >&2; exit 1; }
  rom="${settings[0]}";save="${settings[1]}";profile="${settings[2]}";core="${settings[3]}";ext="${settings[4]}"
fi
case "$seconds:$port" in *[!0-9:]*) echo 'Invalid limits' >&2; exit 2;; esac
[ -n "$seconds" ] && [ -n "$port" ] && [ "$port" -ge 1 ] && [ "$port" -le 65535 ] || exit 2
[ -f "$rom" ] && { [ -z "$save" ] || [ -f "$save" ]; } && [ -f "$core" ] && [ -x "$ROOT/bin/retro-canvas" ] || { echo 'Missing test ROM, save or native binary' >&2; exit 1; }
if pgrep -x retroarch >/dev/null || pgrep -x RetroArch >/dev/null; then echo 'RetroArch is already running' >&2; exit 1; fi
[ ! -e /run/lowerdeck.pid ] || { echo 'Existing lowerdeck lease; not starting a competing panel' >&2; exit 1; }
export XDG_RUNTIME_DIR=/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1
for socket in "$XDG_RUNTIME_DIR"/sway-ipc*.sock; do
  [ ! -S "$socket" ] || { export SWAYSOCK="$socket"; break; }
done
swaymsg -t get_outputs | python3 -c 'import json,sys; d={x["name"]:x for x in json.load(sys.stdin)}; assert all(d[n]["active"] and d[n]["current_mode"]["width"]==1024 and d[n]["current_mode"]["height"]==768 for n in ("DSI-1","DSI-2"))'
session=$(mktemp -d "$ROOT/runs/live-XXXXXXXX")
printf '%s\n' "$session" > "$ROOT/runs/latest.txt"
exec > >(tee -a "$session/launcher.log") 2>&1
echo "Session: $session"
case "$ext" in gba) system=gba;; sfc|smc) system=snes;; *) echo "Unsupported system extension" >&2; exit 1;; esac
profile_path="$ROOT/profile/$system/${profile#${system}-}/profile.json"
python3 - "$rom" "$profile_path" "$session/game.$ext" <<'PYROM'
import hashlib,json,sys,zipfile
from pathlib import Path
source,profile,dest=map(Path,sys.argv[1:]);expected=json.loads(profile.read_text())["sha1"]
if source.suffix.lower()==".zip":
 with zipfile.ZipFile(source) as archive:
  matches=[archive.read(i) for i in archive.infolist() if not i.is_dir() and Path(i.filename).suffix.lower() in (".gba",".sfc",".smc") and i.file_size<=16*1024*1024]
  matches=[data for data in matches if hashlib.sha1(data).hexdigest()==expected]
 if len(matches)!=1:raise SystemExit("ZIP must contain exactly one ROM matching the profile SHA1")
 data=matches[0]
else:data=source.read_bytes()
if hashlib.sha1(data).hexdigest()!=expected:raise SystemExit("Unsupported ROM SHA1")
dest.write_bytes(data)
PYROM
[ -z "$save" ] || cp "$save" "$session/game.srm"
source_hashes() {
  sha256sum "$rom"
  [ -z "$save" ] || sha256sum "$save"
}
source_hashes > "$session/source-before.sha256"
cp "$profile_path" "$session/profile.json"
swaymsg -t get_tree > "$session/before-tree.json"
mode=$(python3 -c 'import json,sys; q=[json.load(open(sys.argv[1]))]; found=[]
while q:
 n=q.pop();q+=n.get("nodes",[])+n.get("floating_nodes",[])
 if n.get("app_id")=="emulationstation":found.append(n.get("fullscreen_mode",0))
if len(found)>1: raise SystemExit("Multiple EmulationStation windows found")
print(found[0] if found else 0)' "$session/before-tree.json")
game_pid= panel_pid= lease=
stop_child() {
  local child="$1"
  kill -TERM "$child" 2>/dev/null || true
  for attempt in {1..40}; do
    kill -0 "$child" 2>/dev/null || break
    sleep .1
  done
  if kill -0 "$child" 2>/dev/null; then kill -KILL "$child" 2>/dev/null || true; fi
  wait "$child" 2>/dev/null || true
}
cleanup() {
  status=$?
  set +e
  if [ -n "$game_pid" ]; then stop_child "$game_pid"; fi
  if [ -n "$panel_pid" ]; then stop_child "$panel_pid"; fi
  for core_dir in "$session/Snes9x" "$session/mGBA"; do
    if [ -d "$core_dir" ] && [ ! -L "$core_dir" ]; then rmdir "$core_dir" 2>/dev/null || true; fi
  done
  if [ "$lease" = yes ] && [ "$(cat /run/lowerdeck.pid 2>/dev/null)" = "$panel_pid" ]; then rm /run/lowerdeck.pid; fi
  case "$mode" in
    2) swaymsg '[app_id="emulationstation"] fullscreen enable global' > "$session/restore-fullscreen.json";;
    1) swaymsg '[app_id="emulationstation"] fullscreen enable' > "$session/restore-fullscreen.json";;
  esac
  if [ "$mode" != 0 ]; then swaymsg '[app_id="emulationstation"] focus' > "$session/restore-focus.json"; fi
  swaymsg -t get_tree > "$session/after-tree.json"
  source_hashes > "$session/source-after.sha256"
  if ! cmp "$session/source-before.sha256" "$session/source-after.sha256"; then echo 'ERROR: source ROM/save hash changed' >&2; status=1; fi
  echo "Launcher finished with status $status"
  exit "$status"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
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
video_driver = "gl"
video_context_driver = "wayland"
video_fullscreen = "false"
video_windowed_fullscreen = "false"
video_window_save_positions = "false"
video_windowed_position_width = "1024"
video_windowed_position_height = "768"
aspect_ratio_index = "0"
video_force_aspect = "true"
video_scale_integer = "true"
video_smooth = "false"
video_shader_enable = "false"
video_filter = ""
video_gpu_screenshot = "false"
screenshots_in_content_dir = "false"
sort_screenshots_by_content_enable = "false"
menu_show_start_screen = "false"
menu_driver = "rgui"
cheevos_enable = "false"
history_list_enable = "false"
audio_enable = "true"
audio_driver = "alsathread"
input_driver = "udev"
input_joypad_driver = "udev"
joypad_autoconfig_dir = "/tmp/joypads"
input_autodetect_enable = "true"
input_player1_a = "x"
input_player1_b = "z"
input_player1_x = "s"
input_player1_y = "a"
input_player1_start = "enter"
input_player1_select = "rshift"
input_player1_l = "q"
input_player1_r = "w"
input_enable_hotkey_btn = "10"
input_exit_emulator_btn = "9"
input_menu_toggle_btn = "2"
CONFIG
if [ "$mode" != 0 ]; then swaymsg '[app_id="emulationstation"] fullscreen disable' > "$session/disable-fullscreen.json"; fi
# New Wayland windows appear on the focused output. Focus the lower display
# before mapping the panel, then make it fullscreen before starting RetroArch.
swaymsg 'focus output DSI-1' > "$session/focus-panel-output.json"
cd "$ROOT"
SDL_VIDEODRIVER=wayland SDL_VIDEO_WAYLAND_WMCLASS=lowerdeck \
 ./bin/retro-canvas --port "$port" --initial-profile "$profile" --game-scale 3 --record "$session/companion.jsonl" --capture-dir "$session/captures" > "$session/companion.log" 2>&1 &
panel_pid=$!
printf '%s\n' "$panel_pid" > "$session/companion.pid"
(set -o noclobber; printf '%s\n' "$panel_pid" > /run/lowerdeck.pid)
lease=yes
panel_started=$SECONDS
while :; do
  kill -0 "$panel_pid" 2>/dev/null || { echo 'Companion exited before opening its window' >&2; exit 1; }
  if python3 -c 'import json,subprocess,sys; tree=json.loads(subprocess.check_output(["swaymsg","-t","get_tree"])); q=[tree]
while q:
 n=q.pop();q+=n.get("nodes",[])+n.get("floating_nodes",[])
 if n.get("pid")==int(sys.argv[1]):
  open(sys.argv[2],"w").write(json.dumps(tree));sys.exit(0)
sys.exit(1)' "$panel_pid" "$session/panel-initial-tree.json"; then
    swaymsg "[pid=\"$panel_pid\"] floating enable, border none, move container to output DSI-1, fullscreen enable" > "$session/place-panel.json"
    break
  fi
  [ "$((SECONDS-panel_started))" -lt 15 ] || { echo 'Timed out waiting for the companion window' >&2; exit 1; }
  sleep .05
done
swaymsg 'focus output DSI-2' > "$session/focus-game-output.json"
/usr/bin/retroarch --verbose -c "$session/retroarch.cfg" -L "$core" "$session/game.$ext" > "$session/retroarch.log" 2>&1 &
game_pid=$!
printf '%s\n' "$game_pid" > "$session/retroarch.pid"
printf '%s\n' "$port" > "$session/port.txt"
echo "Live native test: $session"
placed=no
began=$SECONDS
while kill -0 "$game_pid" 2>/dev/null; do
  kill -0 "$panel_pid" 2>/dev/null || { echo 'Companion exited; stopping this test' >&2; exit 1; }
  if [ "$placed" = no ]; then
    if python3 -c 'import json,subprocess,sys; q=[json.loads(subprocess.check_output(["swaymsg","-t","get_tree"]))]; p=set()
while q:
 n=q.pop();q+=n.get("nodes",[])+n.get("floating_nodes",[])
 if n.get("pid"):p.add(n["pid"])
sys.exit(0 if all(int(x) in p for x in sys.argv[1:]) else 1)' "$game_pid" "$panel_pid"; then
      swaymsg "[pid=\"$game_pid\"] floating enable, border none, move container to output DSI-2, fullscreen enable, focus" > "$session/place-game.json"
      swaymsg -t get_tree > "$session/during-tree.json"
      placed=yes
    fi
  fi
  if [ "$seconds" -gt 0 ] && [ "$((SECONDS-began))" -ge "$seconds" ]; then stop_child "$game_pid";game_pid=;break; fi
  sleep .2
done
if [ -n "$game_pid" ]; then
  if wait "$game_pid"; then echo 'RetroArch exited normally'; else
    status=$?; echo "RetroArch exited with status $status; see $session/retroarch.log" >&2; exit "$status"
  fi
fi
game_pid=
# Allow the collector to record the real transition to disconnected before closing.
sleep 2
