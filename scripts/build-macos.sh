#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
args=()
build_targets=()
if [ "${1:-}" = --app-only ]; then build_targets=(--target retro-canvas retro-canvas-cli); shift; fi
if [ "$(uname -s)" = Darwin ]; then
  # Prefer the native Homebrew tools over cross-architecture remote tooling.
  if [ -x /opt/homebrew/bin/cmake ]; then export PATH="/opt/homebrew/bin:$PATH"; fi
  if [ -d /opt/homebrew/opt/sdl2/lib/cmake/SDL2 ]; then
    args+=(-DSDL2_DIR=/opt/homebrew/opt/sdl2/lib/cmake/SDL2)
  elif [ -d /usr/local/opt/sdl2/lib/cmake/SDL2 ]; then
    args+=(-DSDL2_DIR=/usr/local/opt/sdl2/lib/cmake/SDL2)
  fi
fi
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release ${args[@]+"${args[@]}"} "$@"
cmake --build build/native ${build_targets[@]+"${build_targets[@]}"} -j4
if [ "$(uname -s)" = Darwin ]; then
  swiftc -O scripts/internal/screenshot-logical-size.swift -o build/native/screenshot-logical-size
fi
