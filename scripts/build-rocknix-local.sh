#!/bin/bash
# Linux ARM64 build. Uses docker cp so Docker Desktop file sharing is unnecessary.
set -euo pipefail
cd "$(dirname "$0")/.."
image="${ROCKNIX_BUILD_IMAGE:-retro-canvas-build:lua54-ubuntu24.04}"
if ! docker image inspect "$image" >/dev/null 2>&1; then
  [ -z "${ROCKNIX_BUILD_IMAGE:-}" ] || { echo "Build image not found: $image" >&2; exit 1; }
  docker build --platform linux/arm64 -t "$image" tools/rocknix
fi
staging=$(mktemp -d)
container=
cleanup() {
  [ -z "$container" ] || docker rm -f "$container" >/dev/null
  rm -rf "$staging"
}
trap cleanup EXIT
cp CMakeLists.txt "$staging/"
cp -R src third_party "$staging/"
container=$(docker create --platform linux/arm64 --network none --entrypoint sh "$image" -c \
  'set -eu
   cmake -S /companion-source -B /companion-build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DLUA_LIBRARY=/usr/lib/aarch64-linux-gnu/liblua5.4.a
   cmake --build /companion-build --target retro-canvas retro-canvas-cli retro-canvas-console-installer retro-canvas-console-launcher -j4')
docker cp "$staging" "$container:/companion-source"
docker start -a "$container"
mkdir -p build/rocknix
docker cp "$container:/companion-build/retro-canvas" build/rocknix/retro-canvas
docker cp "$container:/companion-build/retro-canvas-cli" build/rocknix/retro-canvas-cli
docker cp "$container:/companion-build/retro-canvas-console-installer" build/rocknix/retro-canvas-console-installer
docker cp "$container:/companion-build/retro-canvas-console-launcher" build/rocknix/retro-canvas-console-launcher
echo "ARM64 executables: build/rocknix/retro-canvas and build/rocknix/retro-canvas-cli"
