# Console test Port deployment

`scripts/deploy-console.py` builds a Linux ARM64 companion and installs a
separate, game-specific Port on RG DS Plus with ROCKNIX/Sway. It does not modify
the normal game launch flow. Audio is enabled in the test launcher.

Requirements: Python 3.10+, `ssh` and `scp`, Docker Desktop with Linux containers,
and SSH key or agent access. Connect once with `ssh root@CONSOLE_IP` to accept
the host key. The console needs the matching ROM and mGBA or Snes9x core. ROMs
are not transferred or stored in this project. An optional local test save can
be copied to the console during deployment. The `--rom` path is the
full path to the existing ROM on the console. Windows deployment has not been tested on Windows.

From the project root on macOS:

```sh
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game snes-super-metroid --rom "/storage/roms/snes/Super Metroid.sfc"
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game gba-metroid-fusion --rom "/storage/roms/gba/Metroid Fusion.zip"
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game snes-super-mario-world --rom "/storage/roms/snes/Super Mario World.smc"
python3 scripts/deploy-console.py --host root@CONSOLE_IP --game gba-metroid-zero-mission --rom "/storage/roms/gba/My ROM.gba"
```

`--game` uses the composite ID `<system>-<game>`, for example
`snes-super-metroid` identifies `profile/snes/super-metroid/`. Game names
may be reused across systems. The script checks the profile, layout,
components, referenced images, interpreter and shared files before connecting;
it reports missing files in the console. GBA and SNES deployments are currently
supported. Always provide `--rom` with the ROM path on the console.

On Windows PowerShell, replace `python3` with `py -3`. Use `--rom` and optional
`--save` to specify paths **on the console**, or `--local-save` for a save file
on the computer running the deploy. The two save options cannot be combined. The ROM SHA-1 must match the game
profile; ZIPs must contain exactly one matching ROM. Without a save the launcher
starts a new game, unless a default Fusion or Mario save is found. Each session
uses a copy of the save and does not overwrite the source. An uploaded save is
kept with the deployed version; every new Port launch starts from a fresh copy,
and its progress stays in that session rather than the regular game save.

```sh
python3 scripts/deploy-console.py --host rgdsplus.local --game snes-super-metroid --rom "/storage/roms/snes/My ROM.sfc" --save "/storage/roms/saves/retroarch/snes/My save.srm"
```

For a local test save (the file must be a battery SRAM save, not a save state):

```sh
python3 scripts/deploy-console.py --host rgdsplus.local --game snes-super-metroid --rom "/storage/roms/snes/My ROM.sfc" --local-save "/path/on/my-computer/test.srm"
```

Each deployed version records launcher output in `current/runs/launcher.log`.
Once a session starts, `current/runs/latest.txt` points to its directory, where
`launcher.log`, `retroarch.log`, `companion.log` and `companion.jsonl` provide
startup, emulator and panel diagnostics. A failed startup may only have the
launcher log. Sessions also contain an isolated copy of the ROM and any test
save; they remain on the console, not in this project.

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
