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

## Getting started

Set up and open the Command Center using the guide for your computer:

- **macOS:** Follow the [macOS guide](docs/MACOS.md) to build and install the app.
- **Windows:** Follow the [Windows guide](docs/WINDOWS.md) to build and open the app.

Then choose the path that fits your work:

### Designers and artists

Select a game and use Workshop to preview its Canvas with sample data, without
starting RetroArch. On macOS, **Edit Layout** provides a visual editor. On Windows,
edit the layout and image files and preview the result in Workshop; a visual
editor is planned. Start with the [Workshop guide](docs/WORKSHOP.md), the
[component guide](docs/COMPONENTS.md), and the
[design and art issues](https://github.com/lincolnpomper/retro-canvas/labels/design%20%2F%20art).

### Game profile developers

Game profiles define layouts, components, and game-specific data; Lua
interpreters process data where needed. Start with the
[profile interpreter guide](docs/PROFILE_INTERPRETERS.md), the existing game
profiles below, and [memory sources](docs/MEMORY_SOURCES.md). Workshop can
preview layouts with sample data. Live testing also requires RetroArch, a
compatible core, and your own compatible ROM. The Command Center checks the ROM
against the selected game profile before launching the game.

### Application developers

The Command Center uses native macOS and Windows interfaces, while the Canvas
runtime and shared tools use C++. See [Building and releasing](docs/BUILDING.md)
for platform dependencies and build options, and the
[shared contracts](command-center/shared/CONTRACTS.md) for app and CLI interfaces.
The [contribution guide](CONTRIBUTING.md) explains the fork, test, and pull
request workflow.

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

## Designing layouts

Use the [Workshop](docs/WORKSHOP.md) to preview layout edits with simulated game
data, without a ROM or emulator. The [component guide](docs/COMPONENTS.md)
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
- [Designer resources](docs/DESIGNER_RESOURCES.md)
- [Component guide](docs/COMPONENTS.md)
- [Artwork and extraction](docs/ART_AND_EXTRACTION.md)
- Profile validation: see the `validation.md` file beside each JSON profile in `profile/`
- [Memory sources](docs/MEMORY_SOURCES.md) and [GBA catalog](docs/MEMORY_CATALOG.md)
- Game-specific profiles are described in [Profile interpreters](docs/PROFILE_INTERPRETERS.md).
