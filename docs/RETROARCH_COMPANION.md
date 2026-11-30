# Architecture and Mac sessions

The C++17/SDL2 executable reads game memory through RetroArch's UDP network
control interface, interprets the matching JSON profile, and renders the panel.
RetroArch owns emulation, audio, controls and saves. A worker polls at about 5 Hz;
samples older than one second are not displayed. There is no guaranteed atomic
snapshot: guards reject samples when relevant state changes during collection.

Runtime identification uses CRC32 plus the status and/or memory checks declared by the profile.
The local launcher also checks SHA-1. When a launcher already knows the profile,
it passes `--initial-profile ID` to show the game title and background before data arrives;
the actual game identity is still verified during collection. CRC alone is not cryptographic proof.
Profiles describe the RetroArch read command and address translation; the
collector does not select behavior based on the console or game name. The companion does not write game memory. Profile source
references and ROM identities are recorded in `profile/`.

States include LIVE (gameplay), MAP, PAUSED, WAITING and DISCONNECTED; invalid or
stale data is not retained. Workshop data is simulated. The current fixed logical
screen is 320×240, with one integer scale for the panel. The Mac launcher requests
the same scale for the game and panel; SNES games use 4:3 display aspect while
GBA games retain square-pixel integer scaling. Console scale matching is not yet verified.

## Run a game on Mac

Install CMake, SDL2, RetroArch, matching cores and a compatible ROM. From the
project root:

```sh
./scripts/build-macos.sh
ctest --test-dir build/native --output-on-failure
./scripts/run-game-macos.sh /path/to/game.gba --save /path/to/game.srm --game-scale 2
./scripts/run-game-macos.sh --help
```

The launcher selects a profile by SHA-1, starts separate
RetroArch and companion windows, and copies ROM/save into the configured test sessions directory (default `~/Documents/Retro-Canvas/testing/session-*`).
Sessions are preserved by default; `--discard-session` removes a successful session.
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
be lost in this normalization. The logical panel
canvas is 320×240. Capture commands use the latest active or retained session.
`--export-save` requires a save file produced by the session; export failures
preserve the session. Do not
start with another RetroArch instance running. Configure the RetroArch executable and cores directory in Command Center Settings; `--port` changes the UDP port.

Use `./scripts/clean-runs.sh` to preview saved sessions; `--apply` deletes them
and their contents, including copied saves, without creating a backup. The script refuses cleanup
while RetroArch or the companion is running. Progress does not return to the
source save automatically.

With RetroArch network commands already enabled, connect directly:

```sh
./build/native/retro-canvas --port 55357 --profile-dir profile
./build/native/retro-canvas --headless --port 55357 --samples 20
```

`--record NEW.jsonl` records samples and refuses an existing file; `--capture-dir`
saves PNG captures. See [Workshop](WORKSHOP.md) for simulated layouts and
[console deployment](DEPLOY_CONSOLE.md) for the isolated test Port.

## Scope and next steps

Fusion and Super Metroid have real Mac observations; Super Metroid also ran on
RG DS Plus. Mario has initial Mac readings, while Zero Mission remains simulated.
See the root README for the current status. Validate further gameplay, Windows,
console scaling and normal frontend integration before distribution. FE8 has
experimental active-unit support and needs broader gameplay validation. No release exists yet.

Protocol: [RetroArch network control](https://docs.libretro.com/development/retroarch/network-control-interface/).
