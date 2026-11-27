# Retro Canvas development commands

The examples use the zsh variables configured on this Mac: `ROMS_SNES`,
`ROMS_GBA`, and `RETRO_CANVAS_TEST_SAVES`. These variables are defined in
`~/.zshrc`; `ROMS_GBA` points to `/Volumes/Liszt/ROMs/gba-canvas`, which
contains the extracted GBA ROMs, and `RETRO_CANVAS_TEST_SAVES` points to
`~/Documents/Retro-Canvas/test-saves`. Open a new terminal or run
`source ~/.zshrc` to load them. The ROM volume must be mounted for paths under
`/Volumes/Liszt` to work.

Run the commands below from the project root:

```sh
cd /Users/lincoln/Developer/retro-canvas
```

In live game mode, `run-game-macos.sh` opens **RetroArch and Retro Canvas together**. The ROMs for the first three games below were verified at the listed paths against the current profiles.

## Build and deploy

Run these commands from the project root. The Mac build requires Xcode Command
Line Tools, CMake, SDL2, and Lua. The console build requires Docker Desktop with
Linux containers; deployment also requires Python 3.10+, SSH, SCP, and access
to the console. See the [console deployment guide](DEPLOY_CONSOLE.md) for setup
and ROM compatibility.

| Example | Command |
|---|---|
| Build the Mac app and test executables | `./scripts/build-macos.sh` |
| Build only the Mac app | `./scripts/build-macos.sh --app-only` |
| Build the Linux ARM64 console executable | `./scripts/build-rocknix-local.sh` |
| Deploy using the existing console build | `python3 scripts/deploy-console.py --host rgdsplus.local --game snes-super-metroid --rom "/storage/roms/snes/Super Metroid (Japan, USA) (En,Ja).sfc"` |
| Build and deploy a Super Metroid test Port | `python3 scripts/deploy-console.py --host rgdsplus.local --game snes-super-metroid --rom "/storage/roms/snes/Super Metroid (Japan, USA) (En,Ja).sfc" --build` |
| Show deployment options | `python3 scripts/deploy-console.py --help` |

On this Mac, `rgdsplus.local` uses the existing SSH configuration to connect as
root. Check the connection with `ssh rgdsplus.local`; no `CONSOLE_IP` variable
is needed. Adjust the SSH destination and ROM path if using another console or
if the ROM has moved. Deployment installs a separate game-specific test Port;
it does not change the normal game launch flow. The first console
build creates a Docker image. Without `--build`, deployment uses the existing
`build/rocknix/retro-canvas` and packages the current game files. Building the test executables does not run them;
use the test command under [Screenshots and checks](#screenshots-and-checks).

## Live game in RetroArch + Retro Canvas

| Example | Command |
|---|---|
| Super Metroid with a save, 2× scale | `./scripts/run-game-macos.sh "${ROMS_SNES}/Super Metroid (Japan, USA) (En,Ja).sfc" --save "${RETRO_CANVAS_TEST_SAVES}/snes/super-metroid/jediking12-midgame/Super Metroid.srm" --game-scale 2` |
| Super Metroid with a 100% save, 3× scale | `./scripts/run-game-macos.sh "${ROMS_SNES}/Super Metroid (Japan, USA) (En,Ja).sfc" --save "${RETRO_CANVAS_TEST_SAVES}/snes/super-metroid/shadow-strider-100-percent/test.srm" --game-scale 3` |
| Super Metroid starting a new game | `./scripts/run-game-macos.sh "${ROMS_SNES}/Super Metroid (Japan, USA) (En,Ja).sfc" --game-scale 2` |
| Super Mario World with a save | `./scripts/run-game-macos.sh "${ROMS_SNES}/Super Mario World (U).smc" --save "${RETRO_CANVAS_TEST_SAVES}/snes/super-mario-world/bert-sampson-partial/test.srm" --game-scale 2` |
| Metroid Fusion with a save | `./scripts/run-game-macos.sh "${ROMS_GBA}/Metroid - Fusion (U)(GBANow).gba" --save "${RETRO_CANVAS_TEST_SAVES}/gba/metroid-fusion/legato-rey-endgame/test.srm" --game-scale 2` |
| Metroid Zero Mission with a save | `./scripts/run-game-macos.sh "${ROMS_GBA}/Metroid - Zero Mission (U) [!].gba" --save "${RETRO_CANVAS_TEST_SAVES}/gba/metroid-zero-mission/zophar-5904/test.srm" --game-scale 2` |
| Sacred Stones experimental selected-unit panel | `./scripts/run-game-macos.sh "${ROMS_GBA}/Fire Emblem - The Sacred Stones (U)(TrashMan).gba" --save "${RETRO_CANVAS_TEST_SAVES}/gba/fire-emblem-sacred-stones/zophar-36346/test.srm" --game-scale 2` |
| Run for 30 seconds, deleting the session if it succeeds | `./scripts/run-game-macos.sh "${ROMS_SNES}/Super Metroid (Japan, USA) (En,Ja).sfc" --game-scale 2 --seconds 30 --discard-session` |
| Show all launcher options | `./scripts/run-game-macos.sh --help` |

The Fusion, Zero Mission and Sacred Stones files in `gba-canvas` match their
profile SHA-1 hashes. This identifies the ROM revision, not the completeness of
live support: Zero Mission gameplay validation is pending, and Sacred Stones
has experimental selected-unit readings that need more validation. Fire Emblem (USA,
Australia) does not have a game profile yet.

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

By default, game sessions are kept in `~/Documents/Retro-Canvas/testing/`. The game uses **copies** of the ROM and save; the original save is not overwritten. Run only one RetroArch session at a time.
