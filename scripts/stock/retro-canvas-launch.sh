#!/bin/sh
# Stock OS adapter. The original launcher retains responsibility for the game.
set -u
root=/userdata/retro-canvas-stock
original=$root/original/RA_launch.sh
canvas=$root/retro-canvas
rom=${2-}
watcher=

restore_logo() {
    if [ -n "${game_pid-}" ] && kill -0 "$game_pid" 2>/dev/null &&
       ! pidof subscreen.dge >/dev/null 2>&1; then
        XDG_RUNTIME_DIR=/var/run WAYLAND_DISPLAY=wayland-0 \
            /mnt/vendor/subscreen/launch.sh retro "${system-}" 0 >/dev/null 2>&1 &
    fi
}
watch_game() {
    match=$1
    game=$(printf '%s\n' "$match" | sed -n '1p')
    device=$(printf '%s\n' "$match" | sed -n '2p')
    profile_root=$(printf '%s\n' "$match" | sed -n '3p')
    case "$device" in rg-ds) scale=2 ;; rg-ds-plus) scale=3 ;; *) return ;; esac
    case "$rom" in
        */Roms/GBA/*) system=GBA ;;
        */Roms/SFC/*) system=SFC ;;
        *) return ;;
    esac
    game_pid=
    count=0
    while [ "$count" -lt 300 ]; do
        matches=
        for proc in /proc/[0-9]*; do
            [ "$(readlink "$proc/exe" 2>/dev/null)" = /oem/retro/retroarch ] || continue
            if tr '\000' '\n' < "$proc/cmdline" 2>/dev/null | grep -F -x -- "$rom" >/dev/null; then
                [ -z "$matches" ] || return
                matches=${proc##*/}
            fi
        done
        if [ -n "$matches" ]; then game_pid=$matches; break; fi
        count=$((count + 1))
        sleep 0.1
    done
    [ -n "$game_pid" ] || return
    count=0
    while [ "$count" -lt 300 ]; do
        [ "$(readlink "/proc/$game_pid/exe" 2>/dev/null)" = /oem/retro/retroarch ] || return
        inode=$(awk '$2 == "00000000:D83B" || $2 == "0100007F:D83B" {print $10}' "/proc/$game_pid/net/udp" 2>/dev/null)
        for fd in /proc/"$game_pid"/fd/*; do
            [ -n "$inode" ] || break
            if [ "$(readlink "$fd" 2>/dev/null)" = "socket:[$inode]" ]; then
                logo=$(pidof subscreen.dge 2>/dev/null || :)
                [ -z "$logo" ] || kill $logo 2>/dev/null || :
                panel=
                trap 'if [ -n "$panel" ]; then kill "$panel" 2>/dev/null || :; wait "$panel" 2>/dev/null || :; fi; restore_logo' EXIT
                trap 'exit 0' HUP INT TERM
                SDL_VIDEODRIVER=wayland XDG_RUNTIME_DIR=/var/run WAYLAND_DISPLAY=wayland-0 \
                    "$canvas" --profile-dir "$profile_root/profile" \
                    --assets-dir "$profile_root/profile" --port 55355 \
                    --initial-profile "$game" --session-rom "$rom" --session-pid "$game_pid" \
                    --stock-session --fullscreen-display 1 --game-scale "$scale" &
                panel=$!
                while kill -0 "$panel" 2>/dev/null && kill -0 "$game_pid" 2>/dev/null; do sleep 0.25; done
                return
            fi
        done
        count=$((count + 1))
        sleep 0.1
    done
}

[ -f "$original" ] && [ ! -L "$original" ] || {
    echo 'Retro Canvas: original stock launcher is unavailable.' >&2
    exit 1
}
match=
if [ -n "$rom" ] && [ -x "$canvas" ]; then
    match=$("$canvas" --match-console-rom "$root/profiles" "$rom" 2>/dev/null) || match=
fi
/bin/bash "$original" "$@" &
game_launcher=$!
if [ -n "$match" ]; then
    watch_game "$match" &
    watcher=$!
fi
trap '[ -z "$watcher" ] || kill "$watcher" 2>/dev/null || :; kill "$game_launcher" 2>/dev/null || :' HUP INT TERM
wait "$game_launcher"
result=$?
if [ -n "$watcher" ]; then
    kill "$watcher" 2>/dev/null || :
    wait "$watcher" 2>/dev/null || :
fi
exit "$result"
