# Console test Port deployment

## Native deployment

The macOS Command Center bundles the Linux ARM64 renderer, installer and launcher. Windows packages can include the same binaries from `build/rocknix` (release builds include them). Deployment needs SSH key authentication but not Python or Docker on the installed machine. Add a console in **Settings → Consoles**, specifying a name, model and SSH host. Select it in **Deploy to console**, enter the ROM's absolute path on that console and optionally the absolute path of a save on it. On Windows, specify the SSH user in the host if needed, for example `root@rgdsplus.local`. The ROM SHA-1 must match the selected profile; the source save is copied into each isolated session. A local save upload is not yet supported by this native flow.

**RG DS original is experimental and has not yet been tested on hardware.** The
installer checks that the connected console's active displays match the selected
model before activating a Port. The original uses 640×480 screens and a 2×
Canvas; the Plus uses 1024×768 and a 3× Canvas. Controls, screen order, audio,
performance, exit behavior, and the ROCKNIX environment still need real-device
validation on the original.

## Set up SSH access

Do this once on each computer that will deploy to the console. Enable SSH on
the console, connect both devices to the same network, and find the console's
IP address. The examples below use `root@CONSOLE_IP`: replace `CONSOLE_IP` with
that address in every command and use the same host in Command Center. If you
use a different SSH user or a configured SSH alias, use it instead. You need the
console's SSH password for the initial setup.

1. Open Terminal on macOS or PowerShell on Windows. Connect once:

   ```sh
   ssh root@CONSOLE_IP
   ```

   On the first connection, verify the displayed host-key fingerprint with the
   console before accepting it. Enter the console password, then type `exit` to
   return to your computer. This records the trusted host key.

2. Create an SSH key if you do not already have a suitable one. Check for
   `~/.ssh/id_ed25519` first; do not overwrite an existing key. On Windows the
   same path is under your user profile. If the file does not exist, run:

   ```sh
   ssh-keygen -t ed25519
   ```

   Accept the default path and choose a passphrase. The private key stays on
   your computer; only the `.pub` file is copied to the console.

3. Add your public key to the console. You will be asked for its SSH password.
   On macOS, in Terminal:

   ```sh
   ssh-copy-id -i ~/.ssh/id_ed25519.pub root@CONSOLE_IP
   ```

   On Windows, in PowerShell (with the Windows OpenSSH Client installed):

   ```powershell
   Get-Content "$env:USERPROFILE\.ssh\id_ed25519.pub" | ssh root@CONSOLE_IP 'umask 077; mkdir -p ~/.ssh; cat >> ~/.ssh/authorized_keys'
   ```

4. Make the private key available to the SSH agent so Command Center can
   connect without prompting. On macOS, store the passphrase in Keychain:

   ```sh
   ssh-add --apple-use-keychain ~/.ssh/id_ed25519
   ```

   Add the following to `~/.ssh/config` so macOS can retrieve it on future
   connections (create the file if needed):

   ```sshconfig
   Host CONSOLE_IP
       User root
       IdentityFile ~/.ssh/id_ed25519
       AddKeysToAgent yes
       UseKeychain yes
   ```

   On Windows, enable and start the **OpenSSH Authentication Agent** service
   from an administrator PowerShell, then add the key in your usual user
   PowerShell and enter its passphrase:

   ```powershell
   # Administrator PowerShell
   Set-Service ssh-agent -StartupType Automatic
   Start-Service ssh-agent
   # Your usual user PowerShell
   ssh-add "$env:USERPROFILE\.ssh\id_ed25519"
   ```

5. Verify the exact host you will enter in Command Center. This must succeed
   without asking for a password or passphrase:

   ```sh
   ssh -o BatchMode=yes root@CONSOLE_IP true
   ```

   A successful command normally prints nothing. If it fails, check the host,
   trusted host key, agent and public key. The deploy process runs SSH and SCP
   in batch mode and cannot answer authentication prompts.

For command-line use, first build the native host CLI and run `./scripts/build-rocknix-local.sh`, then run:

```sh
./build/native/retro-canvas-cli --workspace "$PWD" console-deploy --host rgdsplus.local --game gba-metroid-fusion --rom "/storage/roms/gba/Metroid - Fusion (U)(GBANow).zip" --save "/storage/roms/gba/Metroid - Fusion (U)(GBANow).srm"
```

For the original RG DS, pass `--device rg-ds`; the default is `rg-ds-plus`.
Console screenshots can use `capture console --host HOST` to select a console;
without `--host`, the configured default host is used.

The native installer validates the ROM and layout before activating a separate managed Port; it refuses unrelated existing Ports, retains previous versions and does not change the original save. Metroid Fusion installation, gameplay and live panel data were observed on the console, and termination over SSH restored the frontend and preserved the source save. Physical controls and the normal exit combination still need verification. Refresh the EmulationStation game list after installation.

The deploy output identifies the game, console, ROM and optional save. If a Port
already exists but is not managed by Retro Canvas, the error identifies the
file and leaves it untouched; inspect it before moving or renaming it and
retrying. Installations that reach the console installer also append a JSON
record to `/storage/retro-canvas-native/deploy.log`, including the result and any
error. Failures before the installer starts, such as an SSH connection failure,
are reported on the computer and cannot be recorded on the console.

On the 1024×768 RG DS Plus screen, the native GBA launcher uses square pixels at 4× (960×640). SNES uses 4:3 television aspect correction with integer vertical scaling; its pixels are not equally scaled horizontally and vertically. Super Mario World was observed on the console in this mode.

## Legacy Python deployment

`scripts/deploy-console.py` installs a Linux ARM64 companion as a
separate, game-specific Port on RG DS Plus with ROCKNIX/Sway. It does not modify
the normal game launch flow. Audio is enabled in the test launcher.

Requirements: Python 3.10+, `ssh`, `scp`, an existing Linux ARM64 executable,
and SSH key or agent access. Building with `--build` also requires Docker Desktop
with Linux containers. On this Mac, `ssh rgdsplus.local` uses the existing
SSH configuration to connect as root. On another computer, configure an SSH
alias or use `ssh root@<console-ip>`, replacing `<console-ip>` with the console's
IP address; accept the host key on the first connection. Use that same SSH
destination with `--host`. The console needs the matching ROM and mGBA or Snes9x core. ROMs
are not transferred or stored in this project. An optional local test save can
be copied to the console during deployment. The `--rom` path is the
full path to the existing ROM on the console. This legacy Python workflow has
not been validated on Windows; the native deployment path above has been tested
from Windows.

From the project root on macOS:

```sh
python3 scripts/deploy-console.py --host rgdsplus.local --game snes-super-metroid --rom "/storage/roms/snes/Super Metroid (Japan, USA) (En,Ja).sfc"
python3 scripts/deploy-console.py --host rgdsplus.local --game gba-metroid-fusion --rom "/storage/roms/gba/Metroid - Fusion (U)(GBANow).zip"
python3 scripts/deploy-console.py --host rgdsplus.local --game snes-super-mario-world --rom "/storage/roms/snes/Super Mario World (U).smc"
python3 scripts/deploy-console.py --host rgdsplus.local --game gba-metroid-zero-mission --rom "/storage/roms/gba/Metroid - Zero Mission (U) [!].zip"
```

These ROM paths were verified on the RG DS Plus on 2026-11-26. Adjust them for
another console or if the files move; the ROMs must already be on the console.

The experimental Port requests a 4:3 aspect ratio and integer scaling in
RetroArch, using the largest scale that fits the screen. The 4:3 correction can
produce unequal horizontal pixel widths; the panel has its own integer scale.
This applies only to the Port's isolated RetroArch configuration and still needs
verification on the device.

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
`retroarch.log`, `companion.log` and `session-events.jsonl` provide emulator
and panel diagnostics. The events log records changes in collected state,
values or errors at most once every five seconds; it is a sampled summary,
not a trace of every RetroArch response or short-lived transition. Older
sessions may contain a more detailed `companion.jsonl`. A failed startup may only have the
launcher log. Sessions also contain an isolated copy of the ROM and any test
save; they remain on the console, not in this project.

By default, deploy uses `build/rocknix/retro-canvas` without compiling, while
packaging the current layout, images, and other game files. Add `--build` to
compile before deploying, for example after C++ changes. The first build creates
a Docker image. Use `--binary /path/to/retro-canvas` to choose another existing
Linux ARM64 executable. Refresh the EmulationStation game list after installation.

Each game has versioned payloads under `/storage/retro-canvas-native/`
and a managed `Retro Canvas - <game>.sh` Port in `/storage/roms/ports/`.
The new paths are separate from previous test installations, which remain on
the console until manually cleaned up. The installer checks the payload,
ROM, core and layout before activation, retains the previous version and refuses
to overwrite an unrelated Port. It leaves normal launchers and frontend settings
untouched. Exit-control behavior still needs physical verification.
