# Architecture and testing

The C++17/SDL2 executable reads game memory through RetroArch's UDP network
control interface, interprets the matching JSON profile, and renders the panel.
RetroArch owns emulation, audio, controls and saves. A worker polls at about 5 Hz;
samples older than one second are not displayed. There is no guaranteed atomic
snapshot: guards reject samples when relevant state changes during collection.

Runtime identification uses CRC32 plus the GBA header or the SNES system ID.
The local launcher also checks SHA-1. When a launcher already knows the profile,
it passes `--initial-profile ID` to show the game title and background before data arrives;
the actual game identity is still verified during collection. CRC alone is not cryptographic proof.
Snes9x uses `READ_CORE_RAM` with SNES WRAM address conversion; mGBA uses
`READ_CORE_MEMORY`. The companion does not write game memory. Profile source
references and ROM identities are recorded in `profiles/`.

States include LIVE (gameplay), MAP, PAUSED, WAITING and DISCONNECTED; invalid or
stale data is not retained. Workshop data is simulated. The current fixed logical
screen is 320×240, with one integer scale for the panel. The Mac launcher requests
the same integer scale for the game; console scale matching is not yet verified.

## Mac tests

Install CMake, SDL2, RetroArch, matching cores and a compatible ROM. From the
project root:

```sh
./scripts/build-native-local.sh
ctest --test-dir build/native --output-on-failure
./scripts/dev-local.sh /path/to/game.gba --save /path/to/game.srm --game-scale 2
./scripts/test-game.sh fusion
./scripts/test-game.sh super-metroid --game-scale 2
./scripts/test-game.sh mario-world
```

`test-game.sh` is a convenience launcher with local ROM/save paths; use
`dev-local.sh` with your own paths. It selects a profile by SHA-1, starts separate
RetroArch and companion windows, and copies ROM/save into `local/runs/sessions/native-*`.
Successful sessions are removed on exit; errors and interruptions preserve them.
Use `--keep-session` to keep progress, logs and captures, or `--export-save FILE`
to copy the resulting save to a new file without overwriting an existing one.
The source save is checked and preserved. Capture commands use the latest active
or retained session; use `--keep-session` to inspect captures after exiting.
`--export-save` requires a save file produced by the session; export failures
preserve the session. Do not
start with another RetroArch instance running. `RETROARCH` and `RETROARCH_CORE`
can override executable/core paths; `--port` changes the UDP port.

Use `./scripts/clean-runs.sh` to preview cleanup; add `--apply` to preserve
saves and evidence before deleting eligible sessions. The script refuses cleanup
while RetroArch or the companion is running. Progress does not return to the
source save automatically.

With RetroArch network commands already enabled, connect directly:

```sh
./build/native/retro-canvas --port 55357 --profile-dir profiles
./build/native/retro-canvas --headless --port 55357 --samples 20
```

`--record NEW.jsonl` records samples and refuses an existing file; `--capture-dir`
saves BMP captures. See [Workshop](WORKSHOP.md) for simulated layouts and
[console deployment](DEPLOY_CONSOLE.md) for the isolated test Port.

## Scope and next steps

Fusion and Super Metroid have real Mac observations; Super Metroid also ran on
RG DS Plus. Mario has initial Mac readings, while Zero Mission remains simulated.
See the root README for the current status. Validate further gameplay, Windows,
console scaling and normal frontend integration before distribution. FE8 is
experimental and is not loaded by the current executable. No release exists yet.

Protocol: [RetroArch network control](https://docs.libretro.com/development/retroarch/network-control-interface/).
