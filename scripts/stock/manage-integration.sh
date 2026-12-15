#!/bin/sh
# One-time installer: the original launcher is saved and can be restored exactly.
set -eu
root=/userdata/retro-canvas-stock
launcher=/mnt/mod/ctrl/RA_launch.sh
managed=$root/retro-canvas-launch.sh
backup=$root/original/RA_launch.sh
backup_hash=$root/original/RA_launch.sha256
backup_intact() {
    [ -f "$backup" ] && [ ! -L "$backup" ] && [ -f "$backup_hash" ] &&
        [ ! -L "$backup_hash" ] || return 1
    expected=$(cat "$backup_hash") || return 1
    [ "${#expected}" -eq 64 ] || return 1
    case "$expected" in *[!0-9a-f]*) return 1 ;; esac
    actual=$(sha256sum "$backup") || return 1
    [ "${actual%% *}" = "$expected" ]
}
case "${1-}" in
    --install)
        stage=${2-}
        case "$stage" in /userdata/.retro-canvas-integration-*) ;; *) echo 'Invalid stock staging directory.' >&2; exit 1 ;; esac
        [ -d "$stage" ] && [ ! -L "$stage" ] || exit 1
        for name in retro-canvas retro-canvas-launch.sh manage-integration.sh; do
            [ -f "$stage/$name" ] && [ ! -L "$stage/$name" ] || {
                echo 'Stock integration payload is incomplete.' >&2; exit 1;
            }
        done
        [ ! -L "$root" ] || { echo 'Stock integration directory is a symlink.' >&2; exit 1; }
        mkdir -p "$root"
        for name in retro-canvas retro-canvas-launch.sh manage-integration.sh; do
            if [ -e "$root/$name" ] || [ -L "$root/$name" ]; then
                [ -f "$root/$name" ] && [ ! -L "$root/$name" ] &&
                    cmp -s "$stage/$name" "$root/$name" || {
                        echo "Existing stock integration file differs: $root/$name" >&2; exit 1;
                    }
            fi
        done
        for name in retro-canvas retro-canvas-launch.sh manage-integration.sh; do
            if [ ! -e "$root/$name" ]; then
                cp "$stage/$name" "$root/$name"
                chmod 755 "$root/$name"
            fi
        done
        exec /bin/sh "$root/manage-integration.sh" --enable ;;
    --enable)
        [ -f "$managed" ] && [ ! -L "$managed" ] && [ -x "$root/retro-canvas" ] || {
            echo 'Stock integration files are missing.' >&2; exit 1;
        }
        if [ -e "$backup" ] || [ -L "$backup" ]; then
            backup_intact && [ -f "$launcher" ] &&
                [ ! -L "$launcher" ] && cmp -s "$launcher" "$managed" && {
                    echo 'Stock integration already enabled.'; exit 0;
                }
            echo 'An existing launcher backup or modification needs attention.' >&2; exit 1
        fi
        [ -f "$launcher" ] && [ ! -L "$launcher" ] || {
            echo 'Stock launcher is missing or is a symbolic link.' >&2; exit 1;
        }
        mkdir "$root/original" || exit 1
        if ! cp -p "$launcher" "$backup"; then
            rmdir "$root/original" 2>/dev/null || :
            exit 1
        fi
        if ! digest=$(sha256sum "$backup") || ! printf '%s\n' "${digest%% *}" > "$backup_hash"; then
            rm -f "$backup" "$backup_hash"
            rmdir "$root/original" 2>/dev/null || :
            exit 1
        fi
        temp=$(mktemp "${launcher}.retro-canvas.XXXXXX") || exit 1
        trap 'rm -f "$temp"' EXIT
        if ! cp "$managed" "$temp" || ! chmod 755 "$temp" || ! mv "$temp" "$launcher"; then
            echo "Installation failed. The original launcher remains at $backup." >&2
            exit 1
        fi
        echo 'Stock integration enabled.' ;;
    --disable)
        backup_intact && [ -f "$launcher" ] &&
            [ ! -L "$launcher" ] && [ -f "$managed" ] && [ ! -L "$managed" ] &&
            cmp -s "$launcher" "$managed" || {
                echo 'Launcher or backup was modified; nothing was replaced.' >&2; exit 1;
            }
        temp=$(mktemp "${launcher}.retro-canvas.XXXXXX") || exit 1
        trap 'rm -f "$temp"' EXIT
        cp -p "$backup" "$temp"
        mv "$temp" "$launcher"
        rm "$backup" "$backup_hash"
        rmdir "$root/original"
        echo 'Stock integration disabled; original launcher restored.' ;;
    *) echo 'Usage: manage-integration.sh --enable|--disable' >&2; exit 1 ;;
esac
