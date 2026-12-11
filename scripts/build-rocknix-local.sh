#!/bin/bash
# Linux ARM64 build. Uses docker cp so Docker Desktop file sharing is unnecessary.
set -euo pipefail
cd "$(dirname "$0")/.."
image="${ROCKNIX_BUILD_IMAGE:-retro-canvas-build:lua54-ubuntu24.04}"
jobs=4
with_cli=0
cache=1
while [ "$#" -gt 0 ]; do
  case "$1" in
    --jobs) [ "$#" -ge 2 ] || { echo 'Missing job count' >&2; exit 2; }; jobs="$2"; shift 2;;
    --with-cli) with_cli=1; shift;;
    --no-cache) cache=0; shift;;
    -h|--help)
      echo 'Usage: build-rocknix-local.sh [--jobs 1..64] [--with-cli] [--no-cache]'
      exit 0;;
    *) echo "Unknown option: $1" >&2; exit 2;;
  esac
done
[[ "$jobs" =~ ^[1-9][0-9]?$ ]] && [ "$jobs" -le 64 ] || { echo 'Jobs must be between 1 and 64.' >&2; exit 2; }
if [ "${RETRO_CANVAS_SKIP_FORMAT_CHECK:-0}" = 1 ]; then
  : # The parent build already checked the same source tree.
elif command -v cmake >/dev/null 2>&1; then
  cmake -P scripts/format-cpp.cmake
  cmake -DFORMAT_LANGUAGE=Swift -P scripts/format-language.cmake
  cmake -DFORMAT_LANGUAGE=Lua -P scripts/format-language.cmake
else
  echo 'warning: C++ formatting check skipped (CMake is not installed on the host).' >&2
fi
if ! docker image inspect "$image" >/dev/null 2>&1; then
  [ -z "${ROCKNIX_BUILD_IMAGE:-}" ] || { echo "Build image not found: $image" >&2; exit 1; }
  docker build --platform linux/arm64 -t "$image" tools/rocknix
fi
cache_args=(--network none)
if [ "$cache" = 1 ]; then
  image_id=$(docker image inspect "$image" --format '{{.Id}}')
  cache_key=$(printf '%s\n%s\n' "$PWD" "$image_id" | shasum -a 256 | cut -c1-24)
  cache_volume="retro-canvas-rocknix-$cache_key"
  docker volume create "$cache_volume" >/dev/null
  cache_args+=(--mount "type=volume,source=$cache_volume,target=/companion-build")
  echo "Incremental build cache: $cache_volume"
fi
staging=$(mktemp -d)
container=
cleanup() {
  [ -z "$container" ] || docker rm -f "$container" >/dev/null
  rm -rf "$staging"
}
trap cleanup EXIT
cp -p CMakeLists.txt "$staging/"
cp -pR src third_party "$staging/"
artifacts=(retro-canvas retro-canvas-console-installer retro-canvas-console-launcher)
if [ "$with_cli" = 1 ]; then artifacts+=(retro-canvas-cli); fi
container=$(docker create --platform linux/arm64 --cpus "$jobs" "${cache_args[@]}" --entrypoint sh "$image" -c \
  'set -eu
   mkdir -p /companion-build
   command -v flock >/dev/null || { echo "Build image requires flock (util-linux)." >&2; exit 1; }
   exec 9>/companion-build/.retro-canvas.lock
   flock -n 9 || { echo "Build cache is busy; retry later or use --no-cache." >&2; exit 1; }
   cmake -S /companion-source -B /companion-build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DLUA_LIBRARY=/usr/lib/aarch64-linux-gnu/liblua5.4.a
   jobs=$1; shift
   cmake --build /companion-build --target "$@" -j "$jobs"
   mkdir /companion-result
   for artifact in "$@"; do cp "/companion-build/$artifact" /companion-result/; done' sh "$jobs" "${artifacts[@]}")
docker cp "$staging" "$container:/companion-source"
docker start -a "$container"
exit_code=$(docker inspect "$container" --format '{{.State.ExitCode}}')
[ "$exit_code" = 0 ] || { echo "Linux ARM64 build failed (exit $exit_code)." >&2; exit 1; }
mkdir -p build/rocknix
for artifact in "${artifacts[@]}"; do
  docker cp "$container:/companion-result/$artifact" "build/rocknix/$artifact"
done
echo "ARM64 executables: ${artifacts[*]} in build/rocknix"
