# Retro Canvas

A **C++17 + SDL2** companion for RetroArch games. RetroArch runs the game while a
second panel displays memory data using components and PNGs. Data collection,
profile interpretation, and rendering run in the same executable.

**Status: working prototype / Mac development alpha.** The architecture has been
chosen and the initial proofs of concept are complete. This is not yet ready for
distribution: broader game validation, final artwork, Windows validation, and
normal console integration remain.

A native RG DS Plus smoke test displayed a simulated scenario on the lower
screen. A subsequent isolated launcher test confirmed real Super Metroid
operation, including ammunition, map, pause, and disconnection. Launching the
companion through the normal game selection flow remains to be implemented.

## Getting started on Mac

Requirements: Xcode Command Line Tools, CMake, and SDL2 (`brew install cmake sdl2`).
To play, install RetroArch with mGBA for GBA or Snes9x for SNES and provide your
own compatible ROM.

```sh
./scripts/build-native-local.sh
./scripts/validate-layouts.sh
ctest --test-dir build/native --output-on-failure
./scripts/workshop.sh super-metroid normal
```

With local ROMs and saves prepared, run one game at a time:

```sh
./scripts/test-game.sh fusion
./scripts/test-game.sh super-metroid --game-scale 2
./scripts/test-game.sh mario-world
```

The launcher opens RetroArch and the companion in separate windows and copies the
ROM and save into an isolated `local/runs/sessions/native-*` session. Successful sessions are removed on exit; use `--keep-session` to retain progress,
logs and captures. Errors preserve the session. The original save is preserved. See the
[Mac testing guide](docs/RETROARCH_COMPANION.md).

## Designer

See the proposed policy on artwork, game resources, and local extraction in
[art and extraction](docs/ART_AND_EXTRACTION.md). Reference resources must be
reviewed before publication.

The [component guide](assets/COMPONENTS.md) explains available names, PNGs, and
fields. Layouts use `name`, optional x/y coordinates, and containers with relative
positions. Sizes come from PNGs; scaling is global. The companion currently uses
a fixed 320×240 (4:3) logical screen, with a centered canvas and optional
`background-color` and/or `background-image`. The [Workshop](docs/WORKSHOP.md)
reloads layouts, catalogs, PNGs, and simulated data on save. On error it keeps
the last valid version; F5 forces a new attempt.

Simulated data is in `workshop/sample-data/`. The Workshop uses the production
layout by default; `--layout workshop/layouts/super-mario-world.json` selects a
development layout that reuses the game's PNGs.

`./scripts/validate-layouts.sh` checks bounds and overlaps without an emulator,
ROM, or external Python dependencies. Future GitHub integration is described in
the [validation guide](docs/WORKSHOP.md).

## Profiles and validation

For SNES, the current focus is **NTSC, prioritizing USA releases**; PAL is out of
scope for now. Each ROM revision still needs a validated profile and hash-based
identification: NTSC alone does not guarantee compatibility. For GBA we
prioritize USA releases; NTSC/PAL does not apply to the handheld.

| Profile | Observed status |
|---|---|
| Metroid Fusion US | Gameplay, missile changes, map, pause, and disconnection on Mac |
| Super Metroid | Gameplay in Ceres and Crateria, advanced inventory, and real map |
| Super Mario World US | Initial reading at Yoshi's house and pause; normal levels still need validation |
| Zero Mission US | Simulated tests; native companion gameplay validation pending |

Damage, ammunition consumption, and advanced Super Metroid transitions still need
checking. Available reference files or saves do not mean another game is
supported; the FE8 profile remains experimental and is not loaded by the current
executable. See [runs and local data](docs/RETROARCH_COMPANION.md) for temporary sessions.

## Documentation

- [Architecture and Mac testing](docs/RETROARCH_COMPANION.md)
- [Console deployment](docs/DEPLOY_CONSOLE.md)
- [Workshop and layout validation](docs/WORKSHOP.md)
- [Component guide](assets/COMPONENTS.md)
- [Artwork and extraction](docs/ART_AND_EXTRACTION.md)
- [Memory sources](docs/MEMORY_SOURCES.md) and [GBA catalog](docs/MEMORY_CATALOG.md)

The runtime does not depend on the old Python package or include an emulator.
Python is used for development and validation tools. Historical code and
launchers were removed from the active tree and preserved in a verified local
archive; ROMs, saves, sessions, and reports were retained locally.
