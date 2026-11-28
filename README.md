# Retro Canvas

A **C++17 + SDL2** companion for RetroArch games. RetroArch runs the game while a
second panel displays memory data using components and PNGs. Data collection,
profile interpretation, and rendering run in the same executable.

**Status: working prototype / Mac development alpha.** The architecture has been
chosen and the initial proofs of concept are complete. This is not yet ready for
distribution: broader game validation, final artwork, Windows validation, and
normal console integration remain.

A native RG DS Plus smoke test displayed simulated data on the lower
screen. A subsequent isolated launcher test confirmed real Super Metroid
operation, including ammunition, map, pause, and disconnection. Launching the
companion through the normal game selection flow remains to be implemented.

## Getting started on Mac

Requirements: Xcode Command Line Tools, CMake, SDL2, and Lua (`brew install cmake sdl2 lua`).
To play, install RetroArch with mGBA for GBA or Snes9x for SNES and provide your
own compatible ROM.

```sh
./scripts/build-macos.sh
./scripts/validate-layouts.sh
ctest --test-dir build/native --output-on-failure
./scripts/workshop.sh snes-super-metroid
```

With a compatible ROM and optional save, run one game at a time:

```sh
./scripts/run-game-macos.sh /path/to/game.gba --save /path/to/game.srm
./scripts/run-game-macos.sh --help
```

The launcher opens RetroArch and the companion in separate windows and copies the
ROM and save into an isolated the configured test sessions directory (default `~/Documents/Retro-Canvas/testing/session-*`) session. Sessions are retained by default with their progress, logs and captures; use
`--discard-session` to remove a successful session. Errors preserve the session. The original save is preserved. See the
[Mac session guide](docs/RETROARCH_COMPANION.md).

## Designer

The native macOS [Retro Canvas Command Center](command-center/README.md) provides
buttons for the Workshop, layout validation, game testing, and development tools.
The Windows application is planned separately.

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

Each game has one editable simulated data file in `workshop/sample-data/`. The Workshop uses the production
layout by default; `--layout /path/to/layouts-in-progress/game.json` previews a
local draft using the game's components and PNGs. Keep drafts outside the checkout.

`./scripts/validate-layouts.sh` checks bounds and overlaps without an emulator,
ROM, or external Python dependencies. Future GitHub integration is described in
the [validation guide](docs/WORKSHOP.md).

## Profiles and validation

Current profiles target **USA releases**. The supported Super Metroid ROM is a
combined Japan/USA release. Region alone does not establish compatibility: each
profile identifies a particular ROM revision by hash. Other regions and revisions,
including PAL releases, are outside the current scope unless explicitly listed.

| Profile | Observed status |
|---|---|
| Metroid Fusion US | Gameplay, missile changes, map, pause, and disconnection on Mac |
| Super Metroid | Gameplay in Ceres and Crateria, advanced inventory, and real map |
| Super Mario World US | Dragon Coins 0→1→2, death reset and RetroArch pause observed on Mac; other gameplay cases need validation |
| Zero Mission US | Simulated tests; native companion gameplay validation pending |
| Fire Emblem: The Sacred Stones US | Experimental selected-unit readings; HP observed on Mac, further validation pending |

Damage and additional transitions still need checking. Available reference files or saves do not mean another game is
supported; the FE8 profile remains experimental. See [runs and local data](docs/RETROARCH_COMPANION.md) for temporary sessions.

## Documentation

- [Architecture and Mac sessions](docs/RETROARCH_COMPANION.md)
- [Console deployment](docs/DEPLOY_CONSOLE.md)
- [Workshop and layout validation](docs/WORKSHOP.md)
- [Component guide](assets/COMPONENTS.md)
- [Artwork and extraction](docs/ART_AND_EXTRACTION.md)
- Profile validation: see the `validation.md` file beside each JSON profile in `profile/`
- [Memory sources](docs/MEMORY_SOURCES.md) and [GBA catalog](docs/MEMORY_CATALOG.md)

The runtime does not depend on the old Python package or include an emulator.
Python is used for development and validation tools. Historical code and
launchers were removed from the active tree and preserved in a verified local
archive; ROMs, saves and retained sessions remain outside the checkout.

Game-specific snapshot interpretation is described in [Profile interpreters](docs/PROFILE_INTERPRETERS.md).
