# Retro Canvas

**Your favorite games, with a little more room to make them your own.** Retro
Canvas brings useful game information to a second screen called the *Canvas*—a
space for custom artwork.

A **C++17 + SDL2** companion for RetroArch games. RetroArch runs the game while
the Canvas displays information in real time using data read from the game's
memory. Data collection, profile interpretation, and rendering run in the same
executable. Different themes created by designers and developers are planned.

**Status: working prototype / Mac development alpha.** The architecture has been
chosen and the initial proofs of concept are complete. This is not yet ready for
distribution: broader game validation, final artwork, Windows validation, and
normal console integration remain.

On the RG DS Plus, Retro Canvas has displayed simulated information on the
lower screen and information from a running Super Metroid game. Console support
is still in development and testing.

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

## Games and artwork

Retro Canvas does not distribute ROMs, BIOS files, or game saves in its repository
or installers. Users provide their own compatible game files and saves. Game
graphics extracted from ROMs are not included in the repository or installers.

The project uses original artwork for its canvas layouts and Command Center
illustrations. The illustrations represent the second-screen canvas, not the
original game screen. Artists will be credited when their work is added to the
project. See [art and extraction](docs/ART_AND_EXTRACTION.md) for details on
artwork and possible future local extraction.

## Command Center

The native macOS [Retro Canvas Command Center](command-center/README.md) provides
access to the Workshop, layout validation, game testing, and development tools.
The Windows application is planned.

## Designing layouts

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

`./scripts/validate-layouts.sh` checks bounds and overlaps without an emulator
or ROM. Future GitHub integration is described in
the [validation guide](docs/WORKSHOP.md).

## Profiles and validation

Current profiles target **USA releases**. The supported Super Metroid ROM is a
combined Japan/USA release. Region alone does not establish compatibility: each
profile identifies a particular ROM revision by hash. Other regions and revisions,
including PAL releases, are outside the current scope unless explicitly listed.

The repository currently contains profiles for:

- Fire Emblem: The Sacred Stones
- Metroid Fusion
- Metroid: Zero Mission
- Super Mario World
- Super Metroid
- Yoshi's Island

See each game's profile directory for implementation and validation details.

## Documentation

- [Architecture and Mac sessions](docs/RETROARCH_COMPANION.md)
- [Console deployment](docs/DEPLOY_CONSOLE.md)
- [Workshop and layout validation](docs/WORKSHOP.md)
- [Component guide](assets/COMPONENTS.md)
- [Artwork and extraction](docs/ART_AND_EXTRACTION.md)
- Profile validation: see the `validation.md` file beside each JSON profile in `profile/`
- [Memory sources](docs/MEMORY_SOURCES.md) and [GBA catalog](docs/MEMORY_CATALOG.md)
- Game-specific profiles are described in [Profile interpreters](docs/PROFILE_INTERPRETERS.md).

Retro Canvas does not include emulators, ROMs or save games.
