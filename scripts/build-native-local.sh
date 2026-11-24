#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
args=()
if [ "$(uname -s)" = Darwin ]; then
  if [ -d /opt/homebrew/opt/sdl2/lib/cmake/SDL2 ]; then
    args+=(-DSDL2_DIR=/opt/homebrew/opt/sdl2/lib/cmake/SDL2)
  elif [ -d /usr/local/opt/sdl2/lib/cmake/SDL2 ]; then
    args+=(-DSDL2_DIR=/usr/local/opt/sdl2/lib/cmake/SDL2)
  fi
fi
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release "${args[@]}" "$@"
cmake --build build/native --target retro-canvas native-tests layout-tests layout-scenario-tests make-test-replay -j4
