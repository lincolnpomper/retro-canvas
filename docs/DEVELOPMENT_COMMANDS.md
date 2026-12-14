# Retro Canvas development commands

The examples use explicit ROM and save paths. Replace `/path/to/...` with your own files.
The Command Center and scripts share `~/Library/Application Support/Retro Canvas/settings.json`;
use Settings in the app to configure the workspace, output folders, RetroArch and console host.
Changing a folder does not move existing files.

Run the commands below from the project root:

```sh
cd /Users/lincoln/Developer/retro-canvas
```

In live game mode, `run-game-macos.sh` opens **RetroArch and Retro Canvas together**. The ROM must match a supported profile.

## Continuous integration

The GitHub Actions workflow in `.github/workflows/ci.yml` runs on pull requests
and manual dispatch. It builds and tests the shared code on Linux,
builds and tests the macOS app and its local installer without console binaries,
and builds and tests the Windows core and Command Center, validates the Lite
package, and compiles the Lite installer without downloading the full runtime
installer. The Windows script excludes the legacy Python tests as documented
in its build guide.

CI uses simulated data and does not need ROMs or saves. It does not replace
real RetroArch, physical console, clean-machine installation, signing or
distribution tests. The Linux network-namespace test may be skipped if the
runner does not permit namespaces; validate that behavior on the console.

## Native command-line tools

The C++ CLI is built alongside Retro Canvas. Until the CLI is installed on PATH,
run it by its full build path, for example:

```sh
./build/native/retro-canvas-cli --workspace "$PWD" memory-catalog
./build/native/retro-canvas-cli --workspace "$PWD" format --check
./build/native/retro-canvas-cli --workspace "$PWD" memory-references --directory /path/to/memory-references --verify
./build/native/retro-canvas-cli --workspace "$PWD" memory-import --source /path/to/mf-zm-info --output-dir /path/to/new-output
```

The formatter requires `clang-format`; downloading references requires `curl`.
The import command creates a new output directory for review and does not replace
workspace profiles. Native tests can run without Python; if Python is installed,
legacy comparison tests also run. Some legacy tools still require Python. See
[binary CLI migration](BINARY_CLI_MIGRATION.md).

## Build and deploy

Run these commands from the project root. The Mac build requires Xcode Command
Line Tools, CMake, SDL2, and Lua. The console build requires Docker Desktop with
Linux containers; native deployment requires SSH, SCP, and access
to the console. See the [console deployment guide](DEPLOY_CONSOLE.md) for setup
and ROM compatibility.

| Example | Command |
|---|---|
| Build the Mac app and test executables | `./scripts/build-macos.sh` |
| Build only the Mac app | `./scripts/build-macos.sh --app-only` |
| Build the Linux ARM64 console executable | `./scripts/build-rocknix-local.sh` |
| Enable normal game launch integration | `./build/native/retro-canvas-cli --workspace "$PWD" console-integration --host rgdsplus.local --enable` |
| Deploy a game profile using the existing console build | `./build/native/retro-canvas-cli --workspace "$PWD" console-deploy --host rgdsplus.local --game snes-super-metroid --profile-only` |
| Show native CLI commands | `./build/native/retro-canvas-cli --help` |

On this Mac, `rgdsplus.local` uses the existing SSH configuration to connect as
root. Check the connection with `ssh rgdsplus.local`; no `CONSOLE_IP` variable
is needed. Adjust the SSH destination for another console and pass
`--device rg-ds` when deploying to an original RG DS. Restart EmulationStation
after enabling integration, then launch a matching game normally. The first
console build creates a Docker image. Native deployment uses the executables in
`build/rocknix` and packages the current game files. Building the test executables does not run them;
use the test command under [Screenshots and checks](#screenshots-and-checks).

## Live game in RetroArch + Retro Canvas

| Example | Command |
|---|---|
| Super Metroid with a save, 2× scale | `./scripts/run-game-macos.sh "/path/to/snes-roms/Super Metroid (Japan, USA) (En,Ja).sfc" --save "/path/to/test-saves/snes/super-metroid/jediking12-midgame/Super Metroid.srm" --game-scale 2` |
| Super Metroid with a 100% save, 3× scale | `./scripts/run-game-macos.sh "/path/to/snes-roms/Super Metroid (Japan, USA) (En,Ja).sfc" --save "/path/to/test-saves/snes/super-metroid/shadow-strider-100-percent/test.srm" --game-scale 3` |
| Super Metroid starting a new game | `./scripts/run-game-macos.sh "/path/to/snes-roms/Super Metroid (Japan, USA) (En,Ja).sfc" --game-scale 2` |
| Super Mario World with a save | `./scripts/run-game-macos.sh "/path/to/snes-roms/Super Mario World (U).smc" --save "/path/to/test-saves/snes/super-mario-world/bert-sampson-partial/test.srm" --game-scale 2` |
| Metroid Fusion with a save | `./scripts/run-game-macos.sh "/path/to/gba-roms/Metroid - Fusion (U)(GBANow).gba" --save "/path/to/test-saves/gba/metroid-fusion/legato-rey-endgame/test.srm" --game-scale 2` |
| Metroid Zero Mission with a save | `./scripts/run-game-macos.sh "/path/to/gba-roms/Metroid - Zero Mission (U) [!].gba" --save "/path/to/test-saves/gba/metroid-zero-mission/zophar-5904/test.srm" --game-scale 2` |
| Sacred Stones experimental selected-unit panel | `./scripts/run-game-macos.sh "/path/to/gba-roms/Fire Emblem - The Sacred Stones (U)(TrashMan).gba" --save "/path/to/test-saves/gba/fire-emblem-sacred-stones/zophar-36346/test.srm" --game-scale 2` |
| Run for 30 seconds, deleting the session if it succeeds | `./scripts/run-game-macos.sh "/path/to/snes-roms/Super Metroid (Japan, USA) (En,Ja).sfc" --game-scale 2 --seconds 30 --discard-session` |
| Show all launcher options | `./scripts/run-game-macos.sh --help` |

The Fusion, Zero Mission and Sacred Stones files in `gba-canvas` match their
profile SHA-1 hashes. This identifies the ROM revision. Zero Mission has been
observed in a Windows gameplay session, and Sacred Stones provides experimental
selected-unit readings. Fire Emblem (USA, Australia) is a different game from
The Sacred Stones.

## Workshop — Retro Canvas with simulated data

The Workshop does not open RetroArch or require a ROM. It displays the production
layout and PNGs using one editable sample data file per game. Save changes to the
layout, components, images, or sample file to see the preview update automatically.

| Example | Command |
|---|---|
| Super Metroid | `./scripts/workshop.sh snes-super-metroid --scale 2` |
| Super Mario World | `./scripts/workshop.sh snes-super-mario-world --scale 2` |
| Metroid Fusion | `./scripts/workshop.sh gba-metroid-fusion --scale 2` |
| Metroid Zero Mission | `./scripts/workshop.sh gba-metroid-zero-mission --scale 2` |
| Fire Emblem: The Sacred Stones (simulated only) | `./scripts/workshop.sh gba-fire-emblem-sacred-stones --scale 2` |
| Yoshi's Island | `./scripts/workshop.sh snes-yoshis-island --scale 2` |
| Show Workshop options | `./scripts/workshop.sh --help` |

The Yoshi's Island layout is still **simulated**: it does not mean that Retro Canvas can already read the game in RetroArch.

## Screenshots and checks

| Example | Command |
|---|---|
| Capture RetroArch and Retro Canvas from a running Mac session | `./scripts/screenshot-retroarch-and-canvas-macos.sh` |
| Capture both console screens over SSH | `./scripts/screenshot-rgdsplus.sh` |
| Validate all layouts | `./scripts/validate-layouts.sh` |
| Validate only the Super Metroid layout | `./scripts/validate-layouts.sh profile/snes/super-metroid/layout.json` |
| Run the automated tests | `ctest --test-dir build/native --output-on-failure` |
| List old sessions without deleting them | `./scripts/clean-runs.sh` |

The capture scripts invoke the native CLI without Python. Build the Mac tools with
`./scripts/build-macos.sh` or install the Command Center before using them. Console
capture needs a reachable console configured for SSH; Mac capture needs an existing
running session and the bundled image-resize helper.

By default, game sessions are kept in `~/Documents/Retro-Canvas/testing/`. The game uses **copies** of the ROM and save; the original save is not overwritten. Run only one RetroArch session at a time.
