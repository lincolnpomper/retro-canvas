# Binary CLI migration

The `retro-canvas-cli` C++ target is an incremental replacement for Python and shell commands. The migration is not complete. Some replaced Python utilities have been archived outside the repository for local review; remaining Python scripts still support legacy workflows and comparison tests. Windows code paths and development installers have been tested; clean-machine release validation remains outstanding.

Implemented commands:

```text
retro-canvas-cli [--workspace /absolute/path] settings [KEY]
retro-canvas-cli [--workspace /absolute/path] format [--check]
retro-canvas-cli [--workspace /absolute/path] memory-catalog
retro-canvas-cli [--workspace /absolute/path] memory-references --directory DIR [--verify]
retro-canvas-cli [--workspace /absolute/path] memory-import --source DIR [--output-dir NEW_DIR]
retro-canvas-cli [--workspace /absolute/path] mario-placeholders [--output-dir DIR]
retro-canvas-cli [--workspace /absolute/path] console-check --game ID --binary FILE [--json]
retro-canvas-cli [--workspace /absolute/path] console-deploy --host HOST --game ID --rom REMOTE_PATH [--save REMOTE_PATH]
retro-canvas-cli test-keys --pid PID [--hold SECONDS] KEY...  # Linux console
retro-canvas-cli [--workspace /absolute/path] list [--json]
retro-canvas-cli [--workspace /absolute/path] workshop GAME [--scale N] [--layout FILE] [--sample-data FILE]
retro-canvas-cli [--workspace /absolute/path] validate [GAME | --layout FILE] [--json]
retro-canvas-cli [--workspace /absolute/path] new-game ID --system ID --title TITLE --initials ABC
retro-canvas-cli [--workspace /absolute/path] sessions list [--json] | sessions clean [--apply]
retro-canvas-cli [--workspace /absolute/path] capture mac [--session DIR] | capture windows --session DIR | capture console
retro-canvas-cli [--workspace /absolute/path] rom identify FILE [--expected GAME] [--json]
retro-canvas-cli [--workspace /absolute/path] game mac ROM [--expected GAME] [--save FILE]
retro-canvas-cli [--workspace /absolute/path] game windows ROM --expected GAME --retroarch FILE --cores DIR --sessions DIR --experimental [--save FILE]
```

The CLI uses the user's shared settings unless `--workspace` is supplied. The macOS installer includes it at `Retro Canvas Command Center.app/Contents/Resources/bin/retro-canvas-cli`; the installer does not add it to PATH. Both Command Center apps use the CLI for Workshop, validation, game sessions, captures and console deployment. These paths do not need Python. Mac capture uses the bundled compiled image resize helper.

Validation is compared to the existing Python implementation on shipped games and geometry, invalid PNG, and dynamic text fixtures. Native tests also cover validation scenarios, settings, ROM hashes, session safety, reference handling, memory import, placeholders, Workshop reloads and console preflight. The older validator remains available during migration. CLI scaffold writes only a simulated profile; it does not create ROM or live memory support.

Remaining work before a Python-free distribution and development workflow:

- Continue validating both native session launchers against real RetroArch sessions and profile-specific behavior. The previous Mac session script remains available as a reference for critical safety behavior.
- Extend native console gameplay and physical-control validation to more profiles, and migrate remaining remote device helpers and session operations. The legacy console deployment and launcher remain available for comparison.
- Complete parity checks and replace or explicitly retire remaining Python asset-generation, deployment and test tools. The macOS application and installer build now use compiled Swift checks instead of Python. CMake can run native tests without Python; when Python is present, legacy comparison tests also run.
- Continue validating bundled CLI and runtime packaging on clean Mac and Windows installations.
- Continue comparing the C++ validator with the Python reference on additional malformed inputs and edge cases before removing the reference. Existing projects may rely on subtle diagnostics and overlap handling.

Native game sessions and capture paths are available on both platforms. Continue checking real sessions and console capture across supported setups. The native console input helper was exercised over SSH against a real game; physical controls still need verification.

The native memory-reference downloader uses `curl`; source formatting uses `clang-format`. `console-check` validates the Linux ARM64 executable, live profile and catalog assets only; it does not deploy files or validate the remote ROM. The memory importer writes only to a new output folder when explicitly requested, preserving existing profile fields and leaving workspace files untouched for review. Native import and download were tested with synthetic reference fixtures, not the upstream checkout or a real network download.

Native console deployment is available through the CLI and Command Center on macOS and Windows. It checks the ROM SHA-1 on the console, verifies payload checksums, and activates a versioned Port with rollback on installation failures. The launcher copies the verified ROM and optional console save into an isolated session. Installation, update, Metroid Fusion gameplay and live panel data were observed on an RG DS Plus; an SSH termination restored the frontend and left the original save unchanged. Super Mario World deployment from Windows and gameplay on the console were also confirmed. Input was simulated in the earlier test, so physical controls and the normal exit combination still need verification. Launcher failure handling was also tested with simulated processes. The legacy Python deploy and shell launcher remain available during validation. The native command currently accepts a console save path, not a local save upload.
