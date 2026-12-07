# Architecture and Mac sessions

The C++17/SDL2 executable reads game memory through RetroArch's UDP network
control interface, interprets the matching JSON profile, and renders the panel.
RetroArch owns emulation, audio, controls and saves. A worker polls at about 5 Hz;
samples older than one second are not displayed. There is no guaranteed atomic
snapshot: guards reject samples when relevant state changes during collection.

The Windows stable reference tested for network compatibility is RetroArch
**1.22.2**, Git `69a4f0e`, built November 20, 2025. With Snes9x and Super
Metroid it returned the expected CRC in `GET_STATUS`. This was a protocol probe,
not an end-to-end validation of the Windows launcher. The current Windows
launcher rejects this build because it does not support its loopback binding
option. The RetroArch version and network response on Mac still need checking.
Some newer development builds also report version 1.22.2 but omit the CRC, so
the version number alone does not establish compatibility.

The shared collector requires launcher-provided session evidence; it does not
select a game from RetroArch's optional CRC. On Windows the experimental launcher
verifies the selected ROM and its session copy, selects the core, and binds the
profile to the child process and its verified loopback endpoint. The panel also
checks the session copy and monitors that process and endpoint. A transport
failure clears the current sample; the collector retries and only publishes
new data after rechecking the same process, channel and reported content/core.
An observed content/core transition or process/channel loss invalidates the
session; restart it to collect again. This is a homebrew trust
model, not proof against hostile local processes. Changing game or core in the
RetroArch menu requires restarting the session, including changes that cannot be
observed through status. `--initial-profile` alone only selects the initial art.
The Mac launcher passes the verified session ROM and process to the shared
session reader over the existing UDP transport. The user reports successful
local SNES and GBA tests on macOS; details remain to be recorded. The Mac command socket's listening address has not been verified or
restricted by this change. The console launcher has not yet been migrated;
its live collection is unavailable on this branch. Workshop and layout previews
remain available.
The shared UDP reader currently selects the read command and address translation
from the profile's system: GBA uses `READ_CORE_MEMORY`, while SNES uses
`READ_CORE_RAM`. See [communication investigation](RETROARCH_COMMUNICATION_INVESTIGATION.md)
for the reason, compatibility limits, and pending investigation. The companion does not write game memory. Profile source
references and ROM identities are recorded in `profile/`.

States include LIVE (gameplay), MAP, PAUSED, WAITING and DISCONNECTED; invalid or
stale data is not retained. See the [component guide](../assets/COMPONENTS.md)
for logical screen dimensions and panel scaling. The Mac launcher requests
the same scale for the game and panel; SNES games use 4:3 display aspect while
GBA games retain square-pixel integer scaling. On the macOS Vulkan/MoltenVK
driver, framebuffer resize messages let the companion follow later scale changes.
Other drivers retain the configured startup scale.

## Run a game on Mac

Follow the [macOS quick start](../README.md#getting-started-on-mac), then
launch one game at a time from the project root:

```sh
./scripts/run-game-macos.sh /path/to/game.gba --save /path/to/game.srm --game-scale 2
./scripts/run-game-macos.sh --help
```

The launcher selects a profile by SHA-1, not filename, and verifies the copied
ROM. It starts separate RetroArch and companion windows and copies the ROM and
optional save into the configured test sessions directory (by default
`~/Documents/Retro-Canvas/testing/session-*`).
Sessions retain progress, logs, and captures by default. The companion writes
state changes and diagnostic errors to `panel.log`, without repeating unchanged
messages; `companion.jsonl` contains the recorded samples. `--discard-session`
removes a successful session. Failed sessions are retained.
Use `--export-save FILE`
to copy the resulting save to a new file without overwriting an existing one.
The source save is checked and preserved. To capture both the game and a fresh
companion panel snapshot, run `./scripts/screenshot-retroarch-and-canvas-macos.sh`
(optionally passing the session directory). The two PNGs are written to
`~/Documents/Retro-Canvas/screenshots` by default; change the folder in Command Center Settings or its shared settings file. The panel is newly rendered,
not captured from the existing window. RetroArch also writes its original game
capture in the session `captures/` directory. The screenshot script removes Retina backing density from both PNGs while
preserving the game scale; game captures use the rendered video output, including
enabled shaders when supported by the video driver. Retina-only pixel details may
be lost in this normalization. Capture commands use the latest active or retained session.
`--export-save` requires a save file produced by the session; export failures
preserve the session. Do not
start with another RetroArch instance running. Configure the RetroArch executable and cores directory in Command Center Settings; `--port` changes the UDP port.

Use `./scripts/clean-runs.sh` to preview saved sessions; `--apply` deletes them
and their contents, including copied saves, without creating a backup. The script refuses cleanup
while RetroArch or the companion is running. Progress does not return to the
source save automatically.

Direct connection without launcher-bound evidence does not publish game values:

```sh
./build/native/retro-canvas --port 55357 --profile-dir profile
./build/native/retro-canvas --headless --port 55357 --samples 20
```

`--record NEW.jsonl` records samples and refuses an existing file; `--capture-dir`
saves PNG captures. See [Workshop](WORKSHOP.md) for simulated layouts and
[console deployment](DEPLOY_CONSOLE.md) for the isolated test Port.

For live-game evidence and limitations, see each game's `validation.md` in
[`profile/`](../profile/).

Protocol: [RetroArch network control](https://docs.libretro.com/development/retroarch/network-control-interface/).
