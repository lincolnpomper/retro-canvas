# Console test Port deployment

`scripts/deploy-console.py` builds a Linux ARM64 companion and installs a
separate, game-specific Port on RG DS Plus with ROCKNIX/Sway. It does not modify
the normal game launch flow. Audio is disabled in this test launcher.

Requirements: Python 3.10+, `ssh` and `scp`, Docker Desktop with Linux containers,
and SSH key or agent access. Connect once with `ssh root@CONSOLE_IP` to accept
the host key. The console needs the matching ROM and mGBA or Snes9x core. ROMs
and saves are not transferred. Windows deployment has not been tested on Windows.

From the project root on macOS:

```sh
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game super-metroid --rom "/storage/roms/snes/Super Metroid.sfc"
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game metroid-fusion --rom "/storage/roms/gba/Metroid Fusion.zip"
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game mario-world --rom "/storage/roms/snes/Super Mario World.smc"
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game metroid-zero-mission --rom "/storage/roms/gba/My ROM.gba"
```

`--game` accepts a game profile ID rather than a fixed list. The ID must match
`profiles/<system>/<id>.json` and `assets/<system>/<id>/` (currently GBA or
SNES). The script checks the profile, layout, components, referenced images,
interpreter and shared files before connecting; it reports missing files in the
console. `mario-world` remains an alias for `super-mario-world`. Always provide `--rom`
with the ROM path on the console.

On Windows PowerShell, replace `python3` with `py -3`. Use `--rom` and optional
`--save` to specify paths **on the console**. The ROM SHA-1 must match the game
profile; ZIPs must contain exactly one matching ROM. Without a save the launcher
starts a new game, unless a default Fusion or Mario save is found. Each session
uses a copy of the save and does not overwrite the source.

```sh
python3 scripts/deploy-console.py --host rgdsplus.local --game super-metroid --rom "/storage/roms/snes/My ROM.sfc" --save "/storage/roms/saves/retroarch/snes/My save.srm"
```

The first build creates a Docker image; subsequent deploys rebuild the source.
Alternatively, `--binary build/rocknix/retro-canvas` uses an existing
Linux ARM64 ELF. Refresh the EmulationStation game list after installation.

Each game has versioned payloads under `/storage/retro-canvas-native/`
and a managed `Retro Canvas - <game>.sh` Port in `/storage/roms/ports/`.
The new paths are separate from previous test installations, which remain on
the console until manually cleaned up. The installer checks the payload,
ROM, core and layout before activation, retains the previous version and refuses
to overwrite an unrelated Port. It leaves normal launchers and frontend settings
untouched. Exit-control behavior still needs physical verification.

On 2026-11-22, Mac-to-console deployment, three Port launch smoke tests, and a
real Super Metroid session were observed. The three smoke tests are not full
gameplay validation. No release has been made.
