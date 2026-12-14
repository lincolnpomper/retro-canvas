# Retro Canvas on macOS

The macOS Command Center lets you manage games, edit layouts visually, preview
them in Workshop, test games with RetroArch, and deploy to a supported console.
See the [Command Center guide](COMMAND_CENTER.md) for the shared workflow.

## Requirements

- Apple Silicon Mac running macOS 26 or later.
- For game testing: RetroArch with a compatible core and ROM.
- For building: Xcode Command Line Tools, Homebrew, CMake, SDL2, and Lua.
- For building the console binaries: Docker with a Linux container engine.
  The installed app does not need Docker.

## Build and install

From the repository root:

```sh
brew install cmake sdl2 lua
./command-center/macos/build.sh
open "build/command-center/Retro Canvas Command Center.pkg"
```

The build also checks C/C++ formatting when clang-format 21 is available. To
enable this check on a new Mac, install it with `brew install llvm@21`; no PATH
changes are needed. If it is missing or a different version is installed, the
build reports a warning and continues. To apply the formatting, run
`cmake -DFORMAT_APPLY=ON -P scripts/format-cpp.cmake` from the repository root.

To build without Docker, use `--skip-console`. This reuses console binaries in
`build/rocknix` if available; otherwise console deployment is disabled. On
macOS 27, Homebrew libraries may require adding `--minimum-macos 27.2`; the
resulting app will require macOS 27.2 or later.

The local installer is unsigned and not notarized. For build options, release
packaging, and signing details, see [Building and releasing](BUILDING.md).

## First launch

Open **Retro Canvas Command Center** from Applications. The default workspace
is `~/Documents/Retro-Canvas`; use Settings to choose another location or
configure RetroArch, screenshots, and registered consoles. App settings are stored
in `~/Library/Application Support/Retro Canvas/settings.json`.

## Use the app

Select a game and choose **Edit Layout** to design visually or **Run with
Sample Data** to preview it. **Test with game** starts RetroArch and the Canvas
using the selected ROM and an optional save. **Deploy to console** sends the
game profile to a supported console over SSH. Enable integration under
**Settings → Consoles** and open the game normally on the console. See the
[Workshop](WORKSHOP.md), [Mac game sessions](RETROARCH_COMPANION.md), and
[console deployment](DEPLOY_CONSOLE.md) guides for details.
