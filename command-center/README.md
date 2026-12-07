# Retro Canvas Command Center

Release candidates are built manually by the **Build release candidate**
GitHub Actions workflow from `main`. Enter a version such as `0.2.0-rc.1`;
after both platform builds succeed, the workflow publishes a GitHub pre-release
with the macOS Apple Silicon package and Windows x64 Lite installer. The macOS
package is unsigned and not notarized. The Windows Lite installer requires the
Windows App SDK runtime. Build artifacts are retained for seven days. Both
installers use the final application version, without the candidate suffix.

After testing a candidate, run **Promote release candidate** from `main` and
enter its tag, such as `v0.2.0-rc.1`. The workflow verifies its checksums and
creates the stable `v0.2.0` release at the same commit, using the same files
without rebuilding. Choose a new candidate if the files need changes.

The original interactive design reference can be opened locally from [`prototype/`](prototype/README.md). It is separate from the native app.

This guide covers the macOS app. For Windows, see the
[build and usage guide](windows/README.md) and [progress and parity](WINDOWS_PROGRESS.md).
See [REVIEW.md](REVIEW.md) for the macOS workflow review and improvement priorities.
See [Shared code next steps](shared/NEXT_STEPS.md) for the macOS and Windows
consolidation plan.

The [shared contracts](shared/CONTRACTS.md) document CLI messages, game capabilities, settings and sessions for the macOS and Windows interfaces. Interface text and Windows app-owned diagnostics are maintained in the shared [English catalog](localization/en.json), which is included in both app packages. External CLI, system and library error details are preserved as reported by their source.

For development, workspace, settings, catalog, game-test and saved-session code is
grouped under `macos/Sources/{Workspace,Settings,Catalog,GameSession,Sessions}/` and the
corresponding `windows/{Workspace,Settings,Catalog,GameSession,Sessions}/` directories.
Platform interfaces and filesystem integrations remain native; common rules
live in `src/cli`. GameSession contains the native game-test preferences and
launch integration; the CLI and RetroArch communication remain independent of
these UI modules. The game-files dialog and catalog presentation are under
`Catalog`, including Windows game-preference controls and attention messages;
the Windows file pickers and preference persistence remain under `GameSession`.
Capture and Workshop process actions are under each platform's
`Runtime` directory; macOS also keeps its deployment actions and capture and
deployment views there. Windows layout validation execution is under `Workspace`.
macOS tests remain under `macos/tests/`, and Windows tests
remain next to the Windows source directories.

The macOS Command Center is a native SwiftUI application. Its default workspace is `~/Documents/Retro-Canvas`, alongside the existing `testing/` and `screenshots/` folders. On first launch it installs the starter files bundled in the app. If the folder is nonempty and unrecognized, the app asks before replacing matching items, or lets you choose another folder. `.retro-canvas-workspace.json` identifies the workspace and its bundled content version.

Command Center follows the macOS appearance in **System Settings > Appearance**. With **Auto** selected, the app switches between Light and Dark when macOS does, without a restart or an app-specific schedule.

The installed app contains the executables and libraries it needs; Workshop and game sessions do not need a checkout, Homebrew or a compiler. The workspace contains `profile` (game layouts, components, Lua interpreters and images) and `sample-data` (editable simulated data for Workshop), alongside local sessions and screenshots. Source code, build scripts and tests belong in a development checkout, not the workspace.

When the bundled workspace content changes, the app offers an update. Accepting replaces `profile` and `sample-data` with the bundled versions and moves their previous contents, including edits, to `.retro-canvas-backups/`. On the first update from an older workspace, `workshop/sample-data` is also moved to the backup and new samples are installed at `sample-data`; other files in `workshop` remain untouched. Older workspaces continue to use their existing sample data until updated. Restore desired edits from the backup after updating. Screenshots, test sessions and unrelated files are not replaced. Development files left by older versions are not updated or removed; once no longer needed, they can be removed manually. Choose Later to keep using the current workspace; the same update is not offered again until the bundled content changes, but can be started from Settings > Advanced. Close running tools before updating. Use Settings to select a different workspace.

If a workspace installation or update fails, an alert explains whether the workspace may be incomplete and identifies any backup containing moved files. Changes are not automatically undone; inspect the backup before retrying. Failures are also recorded in the macOS unified log under subsystem `org.retrocanvas.commandcenter`, category `workspace`.

The installer includes game resources from the repository checkout used to build it and the compiled app tools. A release installer can therefore include new games and tool fixes from that release; the app does not download updates from GitHub. Existing settings that point to an older `Command-Center` workspace are retained. Such a folder has no marker until explicitly initialized, so review and back up any work before choosing to replace its bundled folders.

## Shared settings

Open **Settings…** from the app menu, press **⌘,**, or use the button beneath
the system filter in the sidebar.

Settings are saved in `~/Library/Application Support/Retro Canvas/settings.json` and read by the app, binary CLI and command-line scripts. The settings screen configures the workspace, test sessions, screenshots, console SSH host, RetroArch executable and core directory. The same defaults are used when the file does not exist. Changing folders does not move existing files; copy or move your work yourself when needed. An existing unrecognized workspace requires explicit confirmation before its matching folders are replaced. Scripts need Python 3 to read settings. If the settings file is invalid, the app and scripts report an error instead of silently ignoring it.

The file is created on Save. It may also be edited directly; paths must be absolute. Omitted fields use the defaults. For example:

```json
{
  "workspace": "/Users/example/Documents/Retro-Canvas",
  "test_sessions": "/Users/example/Documents/Retro-Canvas/testing",
  "screenshots": "/Users/example/Documents/Retro-Canvas/screenshots",
  "console_host": "rgdsplus.local",
  "retroarch": "/Applications/RetroArch.app/Contents/MacOS/RetroArch",
  "retroarch_cores": "/Users/example/Library/Application Support/RetroArch/cores"
}
```

The binary CLI and the legacy screenshot, Workshop and macOS session scripts read this file directly. The console deployment CLI still takes its SSH host as an explicit `--host` argument; the app passes the configured console host to it.

The app checks common prerequisites on launch, on game selection, after saving Settings, and when it becomes active. When something is missing, a banner explains the affected setup and disables the relevant action; **Recheck** refreshes the results. The test-game check includes the selected game's live profile and SNES/GBA core. Workshop remains available independently when only live-game dependencies are missing. These checks verify common file and command availability; they do not verify ROM compatibility, core architecture, console connectivity, or successful live operation.

## Game layouts

In **All Systems**, the sidebar groups games by system. Game names can wrap to
two lines; hover over a row to see its full name. VoiceOver uses the full name.
A detected game-file warning stays on that game's row when you select another
game. Recheck the game or refresh the list after restoring a missing file.
On macOS, **Some features need attention** groups game-file warnings and
missing prerequisites in one card for the selected game. **Settings…** is
shown only when a reported issue can be addressed in app settings.

The selected game’s layout is checked automatically at selection and after relevant files change. On macOS the app uses FSEvents and waits one second after changes settle; it does not poll on a timer. The Workshop card shows a warning only when the layout has issues or validation is unavailable. Expand it to see the report. The check covers the validator’s rules and does not replace visual review in Workshop.

Each game has one active layout in its workspace game folder. Workshop, layout validation and live game testing use that layout. Use **Open Files** to access the folder, layout, catalog, images and sample data. The app does not manage multiple layouts or themes for a game. Users can keep additional copies elsewhere and replace the workspace files manually when Workshop is closed; save a backup first and include all required PNGs and the component catalog.

**Manage Test Sessions** lists local Mac test sessions for the selected game. Select completed sessions to move their folders to Trash; this includes their copied ROMs, saves, captures and logs. Original ROMs and saves remain in their original locations. Active sessions are protected, and older sessions without game identification are not listed. Resuming a session is not yet supported.


The decorative illustrations represent the second-screen canvas. They are editable, shared SVG files in `artwork/`, named by game ID. The macOS build copies them into the app; `macos/Sources/GameArtwork.swift` displays them and implements the native initials badges. The Workshop card hides the illustration when the game detail pane is narrow, leaving more room for its controls. These illustrations are not live previews; use Workshop to see the actual layout and data. Unknown game IDs get `default.svg` and generated initials. Windows rendering is not yet implemented or tested; WinUI SVG support may require converting the SVG text to paths or rendering labels separately.

## Build and install on macOS

Building the installer from a checkout requires an Apple Silicon Mac running macOS 26 or newer, Xcode Command Line Tools, CMake, SDL2, Lua and Docker Desktop with Linux containers, to build the console binaries. The installed app does not require Docker. The build uses Homebrew's standard Apple Silicon location (`/opt/homebrew`). Run:

```sh
./command-center/macos/build.sh
open "build/command-center/Retro Canvas Command Center.pkg"
```

For development, `build.sh` can skip stages (see `build.sh --help`):

```sh
./command-center/macos/build.sh --tests-only     # native tools + Swift tests; no Docker, app or installer
./command-center/macos/build.sh --app-only       # app bundle without tests or installer
./command-center/macos/build.sh --skip-console   # reuse console binaries already in build/rocknix
./command-center/macos/build.sh --skip-console --app-only # quick app build; no Docker, tests or installer
```

`--skip-tests` and `--skip-package` skip single stages. Signed builds must run every stage.

`--clean` deletes `build/command-center` (app, installer and native tools) before building; `--clean-only` deletes it and exits. Neither touches `build/rocknix`, whose console binaries need Docker to rebuild.

The console stage builds only the three Linux ARM64 executables bundled for
deployment; the Linux CLI is optional. Its Docker build reuses an incremental
named volume isolated by checkout path and build image ID. Temporary containers
are removed, but the cache volume remains and is not affected by `--clean`.
Concurrent use of the same cache fails explicitly rather than corrupting it.
No existing services, ports, Docker settings or host bind mounts are changed.
To build the console artifacts independently:

```sh
./scripts/build-rocknix-local.sh --jobs 2
./scripts/build-rocknix-local.sh --with-cli
./scripts/build-rocknix-local.sh --no-cache
```

The default is four jobs; `--jobs 1` reduces resource use further. The container's
CPU quota matches the job count. `--no-cache` uses a temporary build directory
without changing the existing cache. Custom build images must provide `flock`
(util-linux). If Docker Buildx reports permission errors in its local activity
files, `DOCKER_BUILDKIT=0 ./command-center/macos/build.sh` can use the classic
builder where supported, without changing permissions or Docker configuration.

The minimum macOS defaults to 26.0. Homebrew libraries take the deployment target of the Mac that built them, so on macOS 27 the checks reject a 26.0 build: pass `--minimum-macos 27.2` there (that build then requires macOS 27.2). Build releases on macOS 26 to support both. When Homebrew's SDL2 is `sdl2-compat`, the build also bundles SDL3 (`brew install sdl3`).

The installer places **Retro Canvas Command Center.app** in `/Applications`, where Spotlight and the Applications view can find it. This initial build targets **Apple Silicon and macOS 26 or later**; Intel Macs and older macOS versions are not supported. The installer checks these requirements. `macos/BuildTools/BuildChecks.swift` checks that every included executable and library is arm64, its minimum macOS version does not exceed the app minimum, and it has no unbundled Homebrew dependencies. The build and its native checks do not require Python. The build also expands the final package and runs all bundled Workshop profiles with simulated data. Only tracked project files are included in the initial workspace.

The ordinary build is for local development: the app has an ad-hoc signature, and the installer is unsigned and not notarized. This is not a release-ready package and may be blocked by Gatekeeper on another Mac. For direct distribution, obtain both **Developer ID Application** and **Developer ID Installer** signing identities, then build with:

```sh
./command-center/macos/build.sh \
  --application-identity 'Developer ID Application: NAME (TEAMID)' \
  --installer-identity 'Developer ID Installer: NAME (TEAMID)'
```

Submit the resulting `.pkg` to Apple's notary service with `xcrun notarytool`, wait for acceptance, and staple the ticket with `xcrun stapler` before distributing. Signing and notarization require an Apple Developer account and credentials; the build does not submit anything automatically. The signed/notarized flow and installation on another Mac have not yet been verified.

The app uses native file and folder pickers. macOS may prompt for access to protected folders or screen capture when required; grant access in System Settings if prompted. The app is not sandboxed because it runs tools.

The Command Center uses the bundled CLI for Workshop, layout validation, Mac game sessions, screen capture and console deployment without requiring Python. Some legacy developer scripts in the checkout still require Python 3. Live testing needs RetroArch, the correct core, and a compatible ROM. Build and test buttons in Developer tools appear only when the active workspace is a development checkout; building additionally needs CMake, SDL2 and Lua, and building console executables needs Docker. Validation and console deployment remain available in an ordinary workspace. Console deployment needs SSH and SCP; see `docs/DEVELOPMENT_COMMANDS.md`. Metroid Fusion gameplay and panel data have been observed on the console, but physical controls and the normal exit combination still need testing. Errors and command output are shown in the app. Only one Workshop can be open at a time. Its selected game stays fixed while the user browses other games, edits files, or runs validation; close it before opening another. Capture Screens can run while a game session started by the app is active. File actions open the user's default editor or Finder.

Game testing checks the chosen ROM against the selected game's profile before saving its settings. See the [Mac session guide](../docs/RETROARCH_COMPANION.md#run-a-game-on-mac) for ROM identification and save handling. For games without a live profile, use Workshop instead.

Game test settings are saved per game in `~/Library/Application Support/Retro Canvas/game-test-settings.json`. Choose a ROM, optional save and scale, then press **OK** to save without starting a game. **Test with game** uses the saved options; **Settings…** changes them. The ROM is checked again before each launch. A missing ROM returns to the initial selection state; a missing selected save must be replaced or cleared before launching. The Workshop has its own scale control.

After a successful capture, the app displays thumbnails of the two saved PNGs, with options to open the images or show them in Finder. Mac capture is enabled during a game test started by the Command Center, not in Workshop. Console capture requires SSH and works even when no game is running. Neither action starts a game. See the [Mac session guide](../docs/RETROARCH_COMPANION.md#run-a-game-on-mac) for capture behavior and output paths.

The binary CLI is under `Retro Canvas Command Center.app/Contents/Resources/bin/retro-canvas-cli`. It is not added to PATH automatically. The migration is incomplete; see [binary CLI migration](../docs/BINARY_CLI_MIGRATION.md) for commands and limitations.
