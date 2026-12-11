# Retro Canvas

**Your favorite games, with a little more room to make them your own.** Your
second screen becomes the *Canvas*: a place for useful game information and
artwork made your way.

A **C++17 + SDL2** companion for RetroArch games. RetroArch runs the game while
the Canvas displays information in real time using data read from the game's
memory. Data collection, profile interpretation, and rendering run in the same
executable. Different themes created by designers and developers are planned.

**Status: in development.**

## Platforms

| Platform | What you can do |
| --- | --- |
| macOS | Design layouts visually, preview them, test games, and deploy to the console. |
| Windows | Design layouts visually, preview them, test games, and deploy to the console. |
| RG DS Plus with Rocknix| Play supported games with live Canvas data on the second screen. |
| Android handhelds | Planned. |

Android support is not implemented yet. The planned experience will require
compatible Android handhelds with second screen, RetroArch with supported game core.
For other devices and operating systems, see [handheld compatibility](docs/HANDHELD_COMPATIBILITY.md).

## Getting started

Download the [Command Center for macOS or Windows](https://github.com/lincolnpomper/retro-canvas/releases).
Installers appear on the Releases page when available. Seeing a security warning?
Our [installation guide](docs/INSTALLING.md) explains what to expect.

Then choose how you'd like to use Retro Canvas:

### I just want to play!

Pick a game, send it to your console, and give that second screen something to do!

1. Open the Command Center and choose a supported game.
2. Hit **Deploy to console**, enter your console's SSH host and the absolute
   path to your compatible ROM on the console. Have a save you'd like to use?
   Add its path too.
3. Refresh your EmulationStation game list, find the game under **Ports**, and
   jump in!

Your console needs the matching RetroArch core, and your computer needs SSH key
access to it. See [console deployment](docs/DEPLOY_CONSOLE.md) for setup, save
behavior, and current limitations.

### Designers and artists

Want to give a game a look of your own? Pick a game and open Workshop to preview
its Canvas with sample data—no need to start RetroArch. If you'd like, you can
also contribute your work to the project for others to see and use. On macOS
and Windows, **Edit Layout** provides a visual editor for components, text, and
images. Start with the [Workshop guide](docs/WORKSHOP.md), the
[component guide](docs/COMPONENTS.md), and the
[design and art issues](https://github.com/lincolnpomper/retro-canvas/labels/design%20%2F%20art).

### Game profile developers

Want to help a game come to life on the Canvas? Game profiles define layouts,
components, and game-specific data; Lua
interpreters process data where needed. Start with the
[profile interpreter guide](docs/PROFILE_INTERPRETERS.md), the existing game
profiles below, and [memory sources](docs/MEMORY_SOURCES.md). Workshop can
preview layouts with sample data. Live testing also requires RetroArch, a
compatible core, and your own compatible ROM. The Command Center checks the ROM
against the selected game profile before launching the game.

### Application developers

Set up and open the Command Center using the guide for your computer:

- **macOS:** Follow the [macOS guide](docs/MACOS.md) to build and install the app.
- **Windows:** Follow the [Windows guide](docs/WINDOWS.md) to build and open the app.

The Command Center uses native macOS and Windows interfaces, while the Canvas
runtime and shared tools use C++. See [Building and releasing](docs/BUILDING.md)
for platform dependencies and build options, and the
[shared contracts](command-center/shared/CONTRACTS.md) for app and CLI interfaces.
The [contribution guide](CONTRIBUTING.md) explains the fork, test, and pull
request workflow.

### Code formatting

Developers are encouraged to use the project's formatters before committing.
Builds report one formatting status per language and continue when formatting
differs or a formatter is unavailable; they do not modify source files.

- **C/C++:** clang-format 21; on macOS, install with `brew install llvm@21`
  if the Xcode Command Line Tools do not provide it. Apply with
  `cmake -DFORMAT_APPLY=ON -P scripts/format-cpp.cmake`.
- **Swift:** swift-format from the Swift toolchain or Xcode Command Line Tools.
  Apply with `cmake -DFORMAT_LANGUAGE=Swift -DFORMAT_APPLY=ON -P scripts/format-language.cmake`.
- **Lua:** StyLua 2.6; install on macOS with `brew install stylua`. Apply with
  `cmake -DFORMAT_LANGUAGE=Lua -DFORMAT_APPLY=ON -P scripts/format-language.cmake`.

Swift formatter versions may produce different output; check the reported version
when comparing formatting across machines. Formatting configuration is in
`.clang-format`, `.swift-format`, and `stylua.toml`.

## Games and artwork

Bring your own compatible games and saves, and Retro Canvas will take care of
the second screen. The project does not distribute ROMs, BIOS files, or game
saves in its repository or installers. Game
graphics extracted from ROMs are not included in the repository or installers.

The project uses original artwork for its canvas layouts and Command Center
illustrations. The illustrations represent the second-screen canvas, not the
original game screen. Artists will be credited when their work is added to the
project. See [art and extraction](docs/ART_AND_EXTRACTION.md) for details on
artwork and possible future local extraction.

## Command Center

The native [macOS](docs/MACOS.md) and [Windows](docs/WINDOWS.md) Command Center
apps provide the same core workflows for Workshop editing and previews, layout
validation, game testing, console deployment, and development tools, using
controls suited to each platform.

## Designing layouts

Bring your ideas into the [Workshop](docs/WORKSHOP.md) and preview layout edits
with simulated game data, without a ROM or emulator. The [component guide](docs/COMPONENTS.md)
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
