#!/bin/sh
# ROCKNIX adapter: the original launcher remains responsible for the game.
set -u

rom=${1-}
root=/storage/retro-canvas-native
canvas=$root/integration/retro-canvas
original=/usr/bin/runemu.sh
watcher=

# The system launcher stays untouched. EmulationStation merges this owned
# per-system override into its normal configuration at startup.
es_dir=/storage/.config/emulationstation
retroarch_config=/storage/.config/retroarch/retroarch.cfg
system_config=/storage/.config/system/configs/system.cfg
override=$es_dir/es_systems_zz_retro_canvas.cfg
state_dir=$root/integration/settings-state
setting_lines() {
    awk -v key="$2" 'index($0,"=") { name=substr($0,1,index($0,"=")-1); gsub(/^[ \t]+|[ \t]+$/, "", name); if (name==key) print }' "$1"
}
write_setting() {
    file=$1 key=$2 value_file=$3
    temp=$(mktemp "${file}.retro-canvas.XXXXXX") || return 1
    if ! cp -p "$file" "$temp" || ! awk -v key="$key" -v value_file="$value_file" '
        index($0,"=") { name=substr($0,1,index($0,"=")-1); gsub(/^[ \t]+|[ \t]+$/, "", name); if (name==key) next }
        { print }
        END { while ((getline line < value_file) > 0) print line; close(value_file) }
    ' "$file" > "$temp" || ! mv "$temp" "$file"; then
        rm -f "$temp"
        return 1
    fi
}
save_setting() {
    [ -f "$1" ] && [ ! -L "$1" ] || return 1
    setting_lines "$1" "$2" > "$3" || return 1
    [ "$(wc -l < "$3")" -le 1 ]
}
managed_settings_unchanged() {
    [ -f "$retroarch_config" ] && [ ! -L "$retroarch_config" ] &&
    [ -f "$system_config" ] && [ ! -L "$system_config" ] &&
    [ "$(setting_lines "$retroarch_config" network_cmd_bind_address)" = 'network_cmd_bind_address = "127.0.0.1"' ] &&
    [ "$(setting_lines "$system_config" rocknix.bottomscreen.type)" = 'rocknix.bottomscreen.type=off' ]
}
integration_override() {
    cat <<'EOF'
<?xml version="1.0"?>
<!-- Retro Canvas managed launcher v1 -->
<systemList>
  <system><name>gba</name><command>/storage/retro-canvas-native/integration/retro-canvas-launch.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command></system>
  <system><name>snes</name><command>/storage/retro-canvas-native/integration/retro-canvas-launch.sh %ROM% -P%SYSTEM% --core=%CORE% --emulator=%EMULATOR% --controllers="%CONTROLLERSCONFIG%"</command></system>
</systemList>
EOF
}
case "$rom" in
    --install-rocknix)
        stage=${2-}
        case "$stage" in /storage/.cache/retro-canvas-integration-*) ;; *) echo 'Invalid staging directory.' >&2; exit 1 ;; esac
        [ -f "$stage/retro-canvas" ] && [ -f "$stage/retro-canvas-launch.sh" ] || {
            echo 'Integration payload is incomplete.' >&2; exit 1;
        }
        if [ -e "$root/integration" ] || [ -L "$root/integration" ]; then
            if [ ! -L "$root/integration" ] && [ ! -L "$canvas" ] &&
               [ ! -L "$root/integration/retro-canvas-launch.sh" ] &&
               cmp -s "$stage/retro-canvas" "$canvas" &&
               cmp -s "$stage/retro-canvas-launch.sh" "$root/integration/retro-canvas-launch.sh"; then
                exec "$root/integration/retro-canvas-launch.sh" --enable-rocknix
            fi
            echo 'Integration directory already exists; nothing was replaced.' >&2; exit 1
        fi
        legacy=$es_dir/scripts/game-start/retro-canvas-normal-probe.sh
        legacy_backup=$root/experimental-hook.saved
        legacy_moved=0
        if [ -e "$legacy" ] || [ -L "$legacy" ]; then
            if [ -L "$legacy" ] || [ -e "$legacy_backup" ] || [ -L "$legacy_backup" ] ||
               [ "$(cat "$legacy")" != '#!/bin/sh
exec python3 /storage/retro-canvas-experiment/rocknix-normal-probe.py "$@"' ]; then
                echo 'An unrecognized experimental hook exists; it was left unchanged.' >&2; exit 1
            fi
        fi
        mkdir -p "$root" && mkdir "$root/integration" || exit 1
        if [ -f "$legacy" ]; then
            if mv "$legacy" "$legacy_backup"; then legacy_moved=1
            else rmdir "$root/integration" 2>/dev/null || :; exit 1; fi
        fi
        if cp "$stage/retro-canvas" "$canvas" &&
           cp "$stage/retro-canvas-launch.sh" "$root/integration/retro-canvas-launch.sh" &&
           chmod 755 "$canvas" "$root/integration/retro-canvas-launch.sh" &&
           "$root/integration/retro-canvas-launch.sh" --enable-rocknix; then
            exit 0
        fi
        rm -f "$canvas" "$root/integration/retro-canvas-launch.sh"
        rmdir "$root/integration" 2>/dev/null || :
        if [ "$legacy_moved" -eq 1 ]; then
            if [ -e "$legacy" ] || [ -L "$legacy" ] || ! mv "$legacy_backup" "$legacy"; then
                echo "Could not restore the experimental hook; backup: $legacy_backup" >&2
            fi
        fi
        echo 'Integration installation failed; the launcher was not changed.' >&2
        exit 1 ;;
    --enable-rocknix)
        [ -d "$es_dir" ] && [ -x "$canvas" ] || { echo 'Console integration files are missing.' >&2; exit 1; }
        [ ! -e "$es_dir/scripts/game-start/retro-canvas-normal-probe.sh" ] || {
            echo 'An experimental Retro Canvas hook is installed; remove it before enabling integration.' >&2; exit 1;
        }
        for existing in "$es_dir"/es_systems_*.cfg; do
            [ ! -e "$existing" ] || { echo "A systems override already exists: $existing" >&2; exit 1; }
        done
        mkdir "$state_dir" || { echo 'Integration settings backup already exists or cannot be created.' >&2; exit 1; }
        if ! save_setting "$retroarch_config" network_cmd_bind_address "$state_dir/retroarch.before" ||
           ! save_setting "$system_config" rocknix.bottomscreen.type "$state_dir/system.before"; then
            rm -f "$state_dir/retroarch.before" "$state_dir/system.before"
            rmdir "$state_dir" 2>/dev/null || :
            echo 'Cannot safely back up console settings; check for duplicate settings.' >&2; exit 1
        fi
        printf '%s\n' 'network_cmd_bind_address = "127.0.0.1"' > "$state_dir/retroarch.managed"
        printf '%s\n' 'rocknix.bottomscreen.type=off' > "$state_dir/system.managed"
        if ! write_setting "$retroarch_config" network_cmd_bind_address "$state_dir/retroarch.managed" ||
           ! write_setting "$system_config" rocknix.bottomscreen.type "$state_dir/system.managed" ||
           ! (set -C; integration_override > "$override"); then
            write_setting "$retroarch_config" network_cmd_bind_address "$state_dir/retroarch.before" || {
                echo "Could not restore RetroArch settings; backup: $state_dir" >&2; exit 1;
            }
            write_setting "$system_config" rocknix.bottomscreen.type "$state_dir/system.before" || {
                echo "Could not restore ROCKNIX settings; backup: $state_dir" >&2; exit 1;
            }
            rm -f "$state_dir/retroarch.before" "$state_dir/system.before" "$state_dir/retroarch.managed" "$state_dir/system.managed"
            rmdir "$state_dir" 2>/dev/null || :
            echo 'Integration activation failed; console settings were restored.' >&2; exit 1
        fi
        echo 'Integration enabled. Restart EmulationStation to apply the change.'
        exit 0 ;;
    --disable-rocknix)
        [ -f "$override" ] && [ ! -L "$override" ] || { echo 'Managed override not found.' >&2; exit 1; }
        if [ "$(cat "$override")" != "$(integration_override)" ]; then
            echo 'Managed override was modified; it was left unchanged.' >&2; exit 1
        fi
        [ -f "$state_dir/retroarch.before" ] && [ -f "$state_dir/system.before" ] &&
        managed_settings_unchanged || {
            echo "Console settings changed or backup is missing; nothing was removed. Check $state_dir." >&2; exit 1;
        }
        write_setting "$retroarch_config" network_cmd_bind_address "$state_dir/retroarch.before" || exit 1
        if ! write_setting "$system_config" rocknix.bottomscreen.type "$state_dir/system.before"; then
            write_setting "$retroarch_config" network_cmd_bind_address "$state_dir/retroarch.managed" || :
            echo 'Could not restore ROCKNIX settings; integration remains enabled.' >&2; exit 1
        fi
        if ! rm "$override"; then
            write_setting "$retroarch_config" network_cmd_bind_address "$state_dir/retroarch.managed" || :
            write_setting "$system_config" rocknix.bottomscreen.type "$state_dir/system.managed" || :
            echo 'Could not remove the override; integration settings were retained.' >&2; exit 1
        fi
        rm -f "$state_dir/retroarch.before" "$state_dir/system.before" "$state_dir/retroarch.managed" "$state_dir/system.managed"
        rmdir "$state_dir" 2>/dev/null || :
        echo 'Integration disabled. Restart EmulationStation to apply the change.'
        exit 0 ;;
esac

stop_watcher() {
    if [ -n "$watcher" ]; then
        kill "$watcher" 2>/dev/null || :
        wait "$watcher" 2>/dev/null || :
        watcher=
    fi
}

watch_game() {
    match=$1
    game=$(printf '%s\n' "$match" | sed -n '1p')
    device=$(printf '%s\n' "$match" | sed -n '2p')
    profile_root=$(printf '%s\n' "$match" | sed -n '3p')
    case "$device" in
        rg-ds) scale=2 ;;
        rg-ds-plus) scale=3 ;;
        *) return ;;
    esac
    [ -f "$profile_root/profile/index.json" ] || return
    pid=
    count=0
    while [ "$count" -lt 300 ]; do
        matches=
        for proc in /proc/[0-9]*; do
            [ "$(readlink "$proc/exe" 2>/dev/null)" = /usr/bin/retroarch ] || continue
            if tr '\000' '\n' < "$proc/cmdline" 2>/dev/null | grep -F -x -- "$rom" >/dev/null; then
                [ -z "$matches" ] || return
                matches=${proc##*/}
            fi
        done
        if [ -n "$matches" ]; then pid=$matches; break; fi
        count=$((count + 1))
        sleep 0.1
    done
    [ -n "$pid" ] || return
    count=0
    while [ "$count" -lt 300 ]; do
        [ "$(readlink "/proc/$pid/exe" 2>/dev/null)" = /usr/bin/retroarch ] || return
        inode=$(awk '$2 == "0100007F:D83B" {print $10}' "/proc/$pid/net/udp" 2>/dev/null)
        for fd in /proc/"$pid"/fd/*; do
            [ -n "$inode" ] || break
            if [ "$(readlink "$fd" 2>/dev/null)" = "socket:[$inode]" ]; then
                # ROCKNIX may power down the lower display when its own content is off.
                # Wake it only for a recognized game, immediately before showing Canvas.
                for sway_socket in /run/0-runtime-dir/sway-ipc*; do
                    [ -S "$sway_socket" ] || continue
                    SWAYSOCK=$sway_socket XDG_RUNTIME_DIR=/run/0-runtime-dir \
                        swaymsg output DSI-1 power on >/dev/null 2>&1 || \
                        echo 'Retro Canvas: could not power on the lower screen.' >&2
                    break
                done
                SDL_VIDEODRIVER=wayland SDL_VIDEO_WAYLAND_WMCLASS=lowerdeck \
                XDG_RUNTIME_DIR=/run/0-runtime-dir WAYLAND_DISPLAY=wayland-1 \
                    "$canvas" --profile-dir "$profile_root/profile" \
                    --assets-dir "$profile_root/profile" --port 55355 \
                    --initial-profile "$game" --session-rom "$rom" --session-pid "$pid" \
                    --rocknix-session --game-scale "$scale" &
                panel=$!
                trap 'kill "$panel" 2>/dev/null || :; wait "$panel" 2>/dev/null || :' EXIT
                trap 'exit 0' HUP INT TERM
                while kill -0 "$panel" 2>/dev/null && kill -0 "$pid" 2>/dev/null; do sleep 0.25; done
                return
            fi
        done
        count=$((count + 1))
        sleep 0.1
    done
}

match=
if [ -n "$rom" ] && [ -x "$canvas" ]; then
    match=$("$canvas" --match-console-rom "$root" "$rom" 2>/dev/null) || match=
fi

"$original" "$@" &
game_launcher=$!
if [ -n "$match" ]; then
    watch_game "$match" &
    watcher=$!
fi
trap 'stop_watcher; kill "$game_launcher" 2>/dev/null || :' HUP INT TERM
wait "$game_launcher"
result=$?
stop_watcher
exit "$result"
