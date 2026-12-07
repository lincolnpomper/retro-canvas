# Retro Canvas

**Your favorite games, with a little more room to make them your own.** Retro
Canvas brings useful game information to a second screen called the *Canvas*—a
space for custom artwork.

A **C++17 + SDL2** companion for RetroArch games. RetroArch runs the game while
the Canvas displays information in real time using data read from the game's
memory. Data collection, profile interpretation, and rendering run in the same
executable. Different themes created by designers and developers are planned.

**Status: in development.**

## Platforms

| Platform | What you can do |
| --- | --- |
| macOS | Design layouts visually, preview them, test games, and deploy to the console. |
| Windows | Preview layouts, edit their files, and test games. The visual layout editor is planned. |
| RG DS Plus with Rocknix| Play supported games with live Canvas data on the second screen. |
| Android handhelds | Planned. |

Android support is not implemented yet. The planned experience will require
compatible Android handhelds with second screen, RetroArch with supported game core.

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

To test a game, follow the [Mac session guide](docs/RETROARCH_COMPANION.md).

## Getting started on Windows

Install the required development tools and dependencies using the
[Windows setup guide](docs/BUILDING.md#set-up-the-toolchains).
From PowerShell at the repository root, build the app and run its tests:

```powershell
.\scripts\build-windows.ps1
```

Launch `build/native/windows-ui/RetroCanvasCommandCenter.exe`. The
[Windows guide](docs/WINDOWS.md) also explains how to build
an installer and configure RetroArch for game testing.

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

The native macOS [Retro Canvas Command Center](docs/MACOS.md) provides
access to the Workshop, layout validation, game testing, and development tools.
The [Windows Command Center](docs/WINDOWS.md) is a working
C++/WinUI development preview with game browsing, layout validation, and Workshop
launching.

To build the macOS Command Center without Docker (console deploy disabled),
run on macOS 26:

```sh
./command-center/macos/build.sh --skip-console
```

On macOS 27, Homebrew libraries require macOS 27, so set the minimum version:

```sh
./command-center/macos/build.sh --skip-console --minimum-macos 27.2
```

That build then runs only on macOS 27.2 or later. Add `--clean` to rebuild
from scratch, or run `--clean-only` to just delete `build/command-center`. See the
[macOS guide](docs/MACOS.md) for all build options.

## Designing layouts

Use the [Workshop](docs/WORKSHOP.md) to preview layout edits with simulated game
data, without a ROM or emulator. The [component guide](assets/COMPONENTS.md)
defines layout syntax, PNG sizing, and Canvas scaling.

## Profiles and validation

Current profiles target **USA releases**. The supported Super Metroid ROM is a
combined Japan/USA release. Region alone does not establish compatibility: each
profile identifies a particular ROM revision by SHA-1, listed in its
`profile.json` file. Other regions and revisions,
including PAL releases, are outside the current scope unless explicitly listed.

All game profiles are in development:

- [Fire Emblem: The Sacred Stones](profile/gba/fire-emblem-sacred-stones/)
- [Metroid Fusion](profile/gba/metroid-fusion/)
- [Metroid: Zero Mission](profile/gba/metroid-zero-mission/)
- [Super Mario World](profile/snes/super-mario-world/)
- [Super Metroid](profile/snes/super-metroid/)
- [Yoshi's Island](profile/snes/yoshis-island/)

Each game directory contains a component catalog and observed live behavior in
`validation.md`. Availability of live testing depends on the platform and the
compatible ROM revision.

## Documentation

- [Contributing](CONTRIBUTING.md)
- [Open issues](https://github.com/lincolnpomper/retro-canvas/issues)
- [Command Center guide](docs/COMMAND_CENTER.md)
- [macOS Command Center](docs/MACOS.md)
- [Windows Command Center](docs/WINDOWS.md)
- [Building and releasing](docs/BUILDING.md)
- [Architecture and Mac sessions](docs/RETROARCH_COMPANION.md)
- [Console deployment](docs/DEPLOY_CONSOLE.md)
- [Workshop and layout validation](docs/WORKSHOP.md)
- [Component guide](assets/COMPONENTS.md)
- [Artwork and extraction](docs/ART_AND_EXTRACTION.md)
- Profile validation: see the `validation.md` file beside each JSON profile in `profile/`
- [Memory sources](docs/MEMORY_SOURCES.md) and [GBA catalog](docs/MEMORY_CATALOG.md)
- Game-specific profiles are described in [Profile interpreters](docs/PROFILE_INTERPRETERS.md).
