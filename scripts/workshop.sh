#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
usage() {
  echo 'Usage: scripts/workshop.sh PROFILE [SCENARIO] [--scale 1..6] [--layout FILE] [--sample-data FILE]'
  echo 'PROFILE is required. Defaults: production layout, normal scenario, scale 1.'
  echo '--layout selects a development layout for the specified profile.'
}
scale=1
scale_given=false
positional=()
extra=()
while [ "$#" -gt 0 ]; do
  case "$1" in
    --scale)
      [ "$#" -ge 2 ] || { usage >&2; exit 2; }
      scale="$2"; scale_given=true; shift 2;;
    --layout|--sample-data)
      [ "$#" -ge 2 ] || { usage >&2; exit 2; }
      extra+=("$1" "$2"); shift 2;;
    -h|--help) usage; exit 0;;
    --*) echo "Unknown option: $1" >&2; usage >&2; exit 2;;
    *) positional+=("$1"); shift;;
  esac
done
[ "${#positional[@]}" -ge 1 ] && [ "${#positional[@]}" -le 3 ] && [ -n "${positional[0]}" ] || { echo "A game profile is required." >&2; usage >&2; exit 2; }
profile="${positional[0]}"
scenario="${positional[1]:-normal}"
if [ "${#positional[@]}" -eq 3 ]; then
  [ "$scale_given" = false ] || { echo 'Specify the scale only once.' >&2; exit 2; }
  scale="${positional[2]}"
fi
scale="${scale%x}"
case "$scale" in
  1|2|3|4|5|6) ;;
  *) echo 'Workshop scale must be an integer from 1 to 6 (for example: --scale 3).' >&2; exit 2;;
esac
[ -x build/native/retro-canvas ] || ./scripts/build-native-local.sh
args=(--workshop "$profile" --scenario "$scenario" --scale "$scale")
if [ "${#extra[@]}" -gt 0 ]; then args+=("${extra[@]}"); fi
exec ./build/native/retro-canvas "${args[@]}"
