# Console deployment and game launch integration

## ROCKNIX normal game launches

On macOS and Windows, the Command Center can enable ROCKNIX integration and send
a game profile to the console. When console deployment files are included, the
installed app bundles the Linux ARM64 binaries and integration script; it needs
SSH key authentication but not Python or Docker.

1. Add the console in **Settings → Consoles**, specifying its name, model and
   SSH host, then choose **Enable integration**. Restart EmulationStation to
   apply the change.
2. Select a supported game, choose **Deploy to console**, and select the console.
   This sends the profile and assets; it does not ask for or transfer a ROM or save.
3. Start the compatible game normally from EmulationStation. The integration
   identifies the ROM against installed profiles and starts the Canvas alongside
   RetroArch. It uses the game's normal save behavior.

The ROM and compatible RetroArch core must already be on the console. The ROM
must match a profile's SHA-1; ZIP archives must contain exactly one ROM. The
integration waits for RetroArch's network command interface on IPv4 localhost
port 55355. The ROM is checked when the game starts, not during profile deployment.
Games without a matching profile continue through the normal launcher.

The integration creates an EmulationStation systems override for GBA and SNES,
sets RetroArch's command bind address to `127.0.0.1`, and sets the ROCKNIX
bottom-screen type to `off` so Canvas can use it. It refuses to enable if another
systems override already exists. **Disable integration** restores the saved
settings if the managed files and settings have not been changed; restart
EmulationStation afterward.

**RG DS original is experimental and has not yet been tested on hardware.** The
installer checks that the console's active displays match the selected model
before deploying a profile. The original uses 640×480 screens and a 2× Canvas;
the Plus uses 1024×768 and a 3× Canvas. Controls, screen order, audio,
performance, exit behavior, and the ROCKNIX environment still need real-device
validation on the original. The Windows Command Center integration also needs
end-to-end validation on Windows and a console.

## Anbernic stock OS (experimental)

On RG DS Plus with the tested Anbernic stock firmware, the Command Center can
enable integration and deploy individual game profiles using the same controls.
Open a compatible game from the system's normal game menu. The integration
temporarily replaces the lower-screen image with the Canvas and restores the
original launcher when disabled. The game and its saves are not transferred.

The RG DS original and Windows workflow have not yet been tested with stock OS.
The console must already have a compatible ROM and RetroArch core. Games without
a matching profile continue through the original launcher. Existing modified
launchers are protected: activation and deactivation refuse to replace files
when the expected managed files or backup do not match.

The tested stock RetroArch exposes its network command interface on UDP port
55355 on all network interfaces. This firmware does not provide the localhost
binding option used on ROCKNIX; while the interface is enabled, devices on the
same network can send it commands. Network isolation is not yet implemented.
The stock firmware may also enable this interface for its own features.

The current installer refuses to overwrite a different existing integration
binary or script. Updating an earlier stock integration requires a supported
upgrade path that has not yet been implemented.

## Set up SSH access

Do this once on each computer that will deploy to the console. Enable SSH on
the console, connect both devices to the same network, and find the console's
IP address. The examples below use `root@CONSOLE_IP`: replace `CONSOLE_IP` with
that address in every command and use the same host in Command Center. If you
use a different SSH user or a configured SSH alias, use it instead. You need the
console's SSH password for the initial setup.

For Anbernic stock OS, you may need to include the SSH user in the Command
Center's **SSH host** field, for example `root@anbernic.local` instead of
`anbernic.local`. The hostname depends on the console and network; you can also
use `root@CONSOLE_IP`.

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

## Command-line deployment

In macOS Terminal, from the project root, build the native host CLI and run
`./scripts/build-rocknix-local.sh`. Then enable the integration and deploy a
profile using the existing console build:

```sh
./build/native/retro-canvas-cli --workspace "$PWD" console-integration --host rgdsplus.local --enable
./build/native/retro-canvas-cli --workspace "$PWD" console-deploy --host rgdsplus.local --game gba-metroid-fusion --profile-only
```

Restart EmulationStation after enabling integration. For an original RG DS, add
`--device rg-ds` to the deploy command; the default is `rg-ds-plus`.
`--game` uses the composite ID `<system>-<game>`. To disable integration:

```sh
./build/native/retro-canvas-cli --workspace "$PWD" console-integration --host rgdsplus.local --disable
```

Console screenshots can use `capture console --host HOST` to select a console;
without `--host`, the configured default host is used.

Profile payloads are versioned under `/storage/retro-canvas-native/`. The
installer validates the payload and layout and appends a JSON record to
`/storage/retro-canvas-native/deploy.log`. Failures before the installer starts,
such as SSH connection failures, are reported on the computer instead.
