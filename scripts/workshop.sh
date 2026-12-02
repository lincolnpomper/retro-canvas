#!/bin/bash
set -euo pipefail
script_dir="$(cd "$(dirname "$0")" && pwd)"
workspace="$(python3 "$script_dir/internal/settings.py" workspace)"
cd "$workspace"
usage() {
  echo 'Usage: scripts/workshop.sh PROFILE [--scale 1..6] [--layout FILE] [--sample-data FILE]'
  echo 'PROFILE is required. Defaults: production layout, sample data, scale 1.'
  echo '--layout selects a development layout for the specified profile.'
}
scale=1
positional=()
extra=()
while [ "$#" -gt 0 ]; do
  case "$1" in
    --scale)
      [ "$#" -ge 2 ] || { usage >&2; exit 2; }
      scale="$2"; shift 2;;
    --layout|--sample-data)
      [ "$#" -ge 2 ] || { usage >&2; exit 2; }
      extra+=("$1" "$2"); shift 2;;
    -h|--help) usage; exit 0;;
    --*) echo "Unknown option: $1" >&2; usage >&2; exit 2;;
    *) positional+=("$1"); shift;;
  esac
done
[ "${#positional[@]}" -eq 1 ] && [ -n "${positional[0]}" ] || { echo "Exactly one game profile is required." >&2; usage >&2; exit 2; }
profile="${positional[0]}"
scale="${scale%x}"
case "$scale" in
  1|2|3|4|5|6) ;;
  *) echo 'Workshop scale must be an integer from 1 to 6 (for example: --scale 3).' >&2; exit 2;;
esac
bundled_binary="$script_dir/../../bin/retro-canvas"
if [ -x "$bundled_binary" ]; then
  binary="$bundled_binary"
else
  ./scripts/build-macos.sh --app-only
  binary=./build/native/retro-canvas
fi
args=(--workshop "$profile" --scale "$scale")
if [ "${#extra[@]}" -gt 0 ]; then args+=("${extra[@]}"); fi
exec "$binary" "${args[@]}"
