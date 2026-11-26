#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
args=()
targets=(retro-canvas native-tests layout-tests layout-scenario-tests make-test-replay)
if [ "${1:-}" = --app-only ]; then targets=(retro-canvas); shift; fi
if [ "$(uname -s)" = Darwin ]; then
  # Prefer the native Homebrew tools over cross-architecture remote tooling.
  if [ -x /opt/homebrew/bin/cmake ]; then export PATH="/opt/homebrew/bin:$PATH"; fi
  if [ -d /opt/homebrew/opt/sdl2/lib/cmake/SDL2 ]; then
    args+=(-DSDL2_DIR=/opt/homebrew/opt/sdl2/lib/cmake/SDL2)
  elif [ -d /usr/local/opt/sdl2/lib/cmake/SDL2 ]; then
    args+=(-DSDL2_DIR=/usr/local/opt/sdl2/lib/cmake/SDL2)
  fi
fi
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release "${args[@]}" "$@"
cmake --build build/native --target "${targets[@]}" -j4
