# Windows Command Center progress

Review date: 2026-12-02. This is a snapshot of the development checkout,
including uncommitted work, not a release or a claim about another machine.
The macOS app and its current source are the functional reference; Windows
uses native conventions rather than copying macOS controls. There is no reliable
percentage of parity: some visible workflows work, but distribution and several
core workflows remain incomplete.

## Comparison with macOS

| Area | macOS reference | Windows status and evidence |
| --- | --- | --- |
| Interface | SwiftUI app with game navigation and artwork | C++/WinUI development preview uses standard WinUI resources and controls for navigation and Settings, with native file and folder pickers. Artwork and game filters work. Visual parity, themes, accessibility, scaling and window sizes need broader checks. |
| Workshop and validation | Workshop, file access and automatic validation | Workshop, file access, validation and debounced native file monitoring work in the preview. A simulated Fire Emblem Workshop was checked; diagnostic presentation and wider interaction testing remain. |
| Settings and workspace | Settings, first-run workspace creation and managed updates with backups | The installed app creates a workspace in local application data on first launch. Existing valid workspaces are reused. Updates back up managed folders and report failures without automatically undoing them. Recovery remains available for journals created by older versions. Clean-machine validation remains pending. |
| ROM, save and scale | Per-game selection and saved preferences | Extracted ROMs are checked against the selected game before saving; save selection and scale persist. Matching and mismatched ROMs and preference editing were checked with temporary settings. On this development machine, GBA ROMs are stored as extracted files in `C:\Games\ROMs\gba-canvas`; the SNES ROMs used were already extracted `.smc` files. ZIP support is not required for the current workflow. |
| Live game test | Isolated local sessions for enabled profiles | Experimental UI launcher supports Fire Emblem: The Sacred Stones, Metroid Fusion, and Metroid: Zero Mission. The session has no fixed five-minute limit; broader game and lifecycle coverage and SNES sessions remain pending. |
| RetroArch | Configurable executable and cores | Configurable paths; the portable development build was tested. When neither path is configured, Windows suggests the first installation found in a limited set of standard and common portable locations. This does not establish compatibility or find custom Steam libraries. The current experimental launcher rejects the installed Steam build; broader Steam compatibility is deferred. |
| Sessions and captures | Session listing and Trash; Mac and console capture where available | The Windows UI lists sessions and offers the Recycle Bin or explicitly confirmed permanent deletion. Local capture requests a game screenshot through the running panel and saves it with a panel snapshot. This implementation still needs a Windows build and real-session validation. Console capture uses Windows OpenSSH; real-console validation and unavailable-bin behavior remain pending. |
| Requirements and diagnostics | Prerequisite checks and action-specific feedback | The WinUI game warning reports game-test program, core and session-path issues, offers Settings and Recheck, and disables live testing when required files are missing. A temporary-settings UI check covered a missing core, navigation to Settings and recovery after Recheck. File existence does not prove compatibility, permissions or network availability; those are checked during launch. Capture and console diagnostics remain pending with those features. |
| Console tools | Mac app can deploy to and capture from the console | Windows supports console deployment and per-game, per-host preferences. A Windows CLI deployment and subsequent game launch were confirmed on the console; UI deployment and installed-package validation remain pending. Console capture also needs real-console validation. |
| Distribution | Mac app bundles its runtime and workspace; release signing remains a separate concern | Windows has unsigned development installers in full and lite variants. Full includes the official Windows App SDK runtime installer; Lite requires a compatible installed runtime. Both install per user and share an identity for upgrades. Local installation, variant upgrades and uninstallation passed with the runtime already installed. Runtime installation on a clean machine, release publishing, licensing, signing and clean-machine testing remain pending. |

## Console deployment on Windows

The Windows development UI now exposes console deployment and saves ROM and save
paths per host and game. The CLI prepares and transfers the same payload used by
macOS. On 2026-12-07, Windows reached an RG DS Plus over SSH and transferred a
payload; the installer rejected an intentionally nonexistent ROM and the remote
staging directory was removed. After rebuilding the ARM64 binaries, the Windows
CLI installed Super Mario World with an existing ROM and save on the RG DS Plus;
the source ROM and save checksums remained unchanged and the managed Port was
executable. On 2026-12-08, the user confirmed that Super Mario World launched and
worked on the console. Deployment initiated from the Windows UI, the installed
Windows package and clean-machine SSH setup still need end-to-end verification.
After a release containing Windows deployment is published, download its Windows
installer from GitHub Releases and test it on a clean Windows installation.
Confirm the package contains all three Linux ARM64 console binaries and perform
deployment from the installed app without Docker or developer tools, using a
properly configured SSH connection. Record the release version and results.

## Workshop validation follow-up

The Windows Command Center also offers **Validate all layouts** under Developer
tools. It runs the shared CLI for the current workspace and presents the results
without blocking the UI. The success flow was checked in a disposable workspace;
the process tests cover reported failures and a missing CLI.

The WinUI Workshop card now shows an expandable warning with the CLI's
individual layout issues, or a validation-unavailable notice. Clean and
in-progress validation do not show a success message. Automatic validation is
retained; a manual retry appears if Windows file monitoring fails.

On 2026-12-01, the CLI and UI were rebuilt on Windows. In a disposable
workspace, a Fire Emblem layout with invalid width and height displayed both
errors in the card; restoring it cleared the warning automatically. Workshop
remained enabled without a ROM. Missing CLI and watcher failure still need a
separate interactive check.
## Shared ROM verification follow-up

The Windows ROM picker already calls `rom identify --expected GAME --json`.
The shared CLI now checks only that profile. Rebuild both Windows targets and
follow the [ROM acceptance checks](shared/NEXT_STEPS.md#rom-verification-on-windows).
The native ROM tests passed on Windows; the disposable-workspace ROM picker checks remain pending.

## Shared catalog follow-up

The shared catalog now replaces Windows' directory scan. Rebuild the CLI and
WinUI app together and follow the [catalog acceptance checks](shared/NEXT_STEPS.md#catalog-verification-on-windows).
To check sidebar warnings in a disposable workspace, select Metroid Fusion,
move its `profile.json` out of the game folder, and wait for the warning.
Select Fire Emblem and confirm Metroid Fusion still shows the native warning
badge at the right edge of the expanded row, alongside the initials and game
title. A long title should truncate before the badge, and the tooltip should
still show the full title. In the compact sidebar, the badge should appear
at the upper-right of the initials, not replace them. Restore the file and
reselect Metroid Fusion (or use **Refresh games**); only the badge should
disappear. Check the badge in light, dark, and contrast themes.

The selected game's **Some features need attention** InfoBar combines catalog
warnings and game-test prerequisites. With the profile missing, check that the
same InfoBar shows the file path and explains why live testing is unavailable,
while Workshop stays enabled. Restore the profile and use **Recheck**. For a
game that supports live testing, temporarily configure an unavailable RetroArch
path and confirm **Settings…** appears in the InfoBar and that fixing the path
clears the corresponding warning.

The Windows build and native catalog tests passed. The missing-file badge, theme and settings scenarios described above remain to be checked interactively.

On 2026-12-07, an isolated development workspace was used to remove and restore
Metroid Fusion's `profile.json` while the game was selected. The game remained
listed, the warning identified the missing file, live testing was disabled and
Workshop remained available. Restoring the file automatically cleared the warning
and re-enabled live testing. In the expanded dark sidebar the warning appeared
beside the game title; in the compact sidebar it overlapped the game initials and
was subsequently hidden while the pane is collapsed. An isolated build was
visually checked: the badge disappears when collapsed and returns when expanded,
while the accessible game name retains its warning. Light and contrast themes
and the Settings/Recheck scenario were not checked in this run.

## Priorities

1. Validate Windows workspace updates, interruption recovery and first-run setup on a clean machine.
2. Extend and validate game sessions, especially SNES; remove experimental
   limits only after lifecycle, isolation, errors and save preservation are tested.
3. Verify Recycle Bin behavior end to end, including when recycling is
   unavailable; validate local game and console captures and diagnostics for
   capture and console tools on Windows.
4. Finish Windows appearance, responsiveness, accessibility and localization;
   package and validate an installer on a clean machine.
   The initial distribution target is a Windows 11 `.exe` installer from GitHub
   Releases, bundling the CLI and assets and handling runtime dependencies without
   developer tools or Python. MSIX is not required for this stage.
5. Improve RetroArch compatibility, including the installed Steam build, without
   maintaining separate application cores.

## Shared and macOS follow-up

- On Windows, an isolated Super Metroid probe with the portable RetroArch
  1.22.2 build (commit `a741ae4`) and Snes9x reported `super_nes` and the
  session content name without CRC in `GET_STATUS`. `READ_CORE_RAM` returned
  WRAM, while `READ_CORE_MEMORY 808000` reported no descriptor. The current
  GBA verified-session fallback therefore cannot be assumed to verify SNES
  ROM identity. SNES must remain disabled until an appropriate identity
  strategy is implemented and verified; this probe did not validate gameplay.
- The macOS and Windows panels already use the same `companion-core` UDP
  transport and profile collector. macOS requires the CRC in `GET_STATUS`;
  Windows adds a GBA-only fallback that verifies ROM memory when CRC is absent.
  RetroArch source at `a741ae42c91b54a254a75c799a0abfe935d5bc2e` builds the
  response without a CRC on every platform, despite the network documentation's
  CRC example: https://github.com/libretro/RetroArch/blob/a741ae42c91b54a254a75c799a0abfe935d5bc2e/command.c#L5976-L6041
  In the isolated Windows probe `GET_MEMORY_MAP` exposed only system RAM and
  save RAM for the tested Snes9x core, so no exposed ROM region was identified.
  This is a protocol-version compatibility issue shared with macOS, not evidence
  of a missing networking library. Do not synthesize a CRC from a filename or
  weaken the collector's running-content identity check. Prefer a common solution
  for both platforms and retain platform-specific process and socket setup only
  where required by the operating system.
- The official Windows stable 1.22.2 (build `69a4f0e`, 2025-11-20) was
  installed separately from the newer development build. In an isolated Super
  Metroid/Snes9x probe, its `GET_STATUS` returned the expected `d63ed5f8` CRC.
  This build does not contain `network_cmd_bind_address`, so the existing Windows
  launcher rejects it before starting a session. Reading status in the probe does
  not establish end-to-end game-session support or validate gameplay. The stable
  release is an important target for ordinary users; compatibility must be
  addressed without silently exposing network commands or weakening identity.
  The user accepted a Windows network permission prompt for RetroArch; this
  did not change the bind behavior. A repeat isolated probe observed the
  stable build listening on `0.0.0.0:55357`, and its status returned the
  expected CRC. The Windows launcher still rejects the build before launch.
- The shared collector uses the original GBA/SNES profile checks again. No new
  `runtime` profile configuration is required. The Windows-only adapter uses
  system-specific core IDs, ROM extension and core filename, and retains paced
  UDP requests. Rebuild and test live games on
  Windows and RG DS Plus before assuming behavior is preserved.
- The tested newer standalone RetroArch omitted the CRC from `GET_STATUS`,
  whereas the installed Steam build returned it. The Mac launcher currently
  expects runtime identification via CRC and does not pass the Windows
  experimental session adapter. A Mac using a build with the same response may
  therefore fail to show live data; reproduce on Mac before choosing a shared
  compatibility solution. The complete-ROM comparison and random follow-up
  checks used experimentally on Windows have cost and limitations and should
  be reviewed rather than assumed to be the final cross-platform design.
- The Mac launcher enables RetroArch's network command interface but does not
  explicitly set a bind address. Verify the actual RetroArch build's listening
  address on Mac and console before deciding whether an adjustment is needed;
  localhost requests alone do not prove the server is restricted to localhost.
- Windows now suggests installations from a limited set of locations when neither
  RetroArch path is configured. Settings tests cover discovery and preservation;
  the Windows settings dialog displayed the local portable installation. The current
  Windows discovery is sufficient; custom Steam library discovery is not planned.
  Compatibility checks and macOS discovery remain pending.
- Existing Lua interpreters transform snapshots collected by C++; they do not
  issue memory requests. Runtime read and identity settings follow the existing GBA/SNES rules.

## Verification history

The Windows console capture path was exercised with a simulated SSH program:
the shared archive parser saved a PNG pair and rejected an unsafe archive, and
the test checked the two display names and Unix line endings in the SSH script.
In an isolated WinUI run, the capture button reported an SSH failure when the
configured console was unreachable. The real RG DS Plus and the success dialog
have not yet been checked from Windows.

The Windows workspace recovery tests cover an interrupted update with the old
profile in backup, a partially installed profile, preservation of layout
projects, invalid journal rejection and a failed update caused by a locked
folder. An isolated application startup also restored a workspace whose profile
was missing from its normal location. These tests simulate interruption; they do
not establish behavior after an actual power failure or on a clean machine.

On 2026-12-03, the Lite development package was exercised with isolated settings
and a disposable workspace. An outdated marker prompted for an update; declining
left the workspace unchanged and the prompt returned. With Workshop running,
accepting the update reported that the tools must be closed. After closing it,
the update succeeded. The previous profile and workshop were backed up, and
testing and screenshots fixtures remained in place. A second
update confirmed that an edited layout was present byte-for-byte in the backup
and replaced with the template layout. Restarting an up-to-date workspace did
not prompt again. This did not exercise an active game session or a clean-machine
installation. The tests used simulated outdated markers, not an installer upgrade.
On 2026-12-03, the user also built and ran the application on Windows and
confirmed that accepting the offered workspace migration worked.

The preview uses a programmatic bootstrap adapted from Microsoft's MIT-licensed
[C++ WinUI sample](https://github.com/microsoft/winappCli/tree/main/samples/cpp-app-winui).
The standalone sample smoke test on November 29 preceded the real UI. The
initial UCRT64 native run passed 21 of 22 tests; `layout-tests` passed on rerun
after `aaf8aa2` added a missing Super Metroid PNG. Python tests were unavailable.
The early toolchains were GCC 16.2.0, CMake 4.5.1, Lua 5.5.1, MSVC 14.44.35207,
Windows SDK 10.0.26100.0, and Windows App SDK 1.8.260317003.

Early live tests wrote RetroArch's global history and mGBA core options. After
redirecting those paths into the session, tests confirmed that both global files
and the original save stayed unchanged. Earlier Steam tests read live memory
but did not verify an active unit; the later portable nightly bound to loopback.
That build omitted CRC32, so the verified GBA session compared loaded ROM
memory with the SHA-1-checked session copy, then sampled random regions on later
reads. This detects accidental changes with high probability, not malicious
local interference. Initial Fire Emblem verification took roughly 18 seconds;
the panel showed Seth at 13/30 HP and updated when another unit was selected.
The user confirmed live Zero Mission data through the UI. In a paced
configuration, Zero Mission samples were roughly 0.27 seconds apart.

Before the subsequent shared-core rollback, Windows native tests: 24 passed after the shared-core refactor; three Command
Center tests passed after the UI integration. Python-based checks were deferred
at the user's request. These historical results do not validate the current changes; rerun on Windows. The last real-game UI test used temporary settings and a
copy of the save; it does not validate a packaged build or the Steam launcher.
Rebuild both Windows targets and rerun their tests, then verify a real GBA
session: ROM identity, live panel data, original-save preservation, normal
shutdown, and failure reporting when a process does not exit within five seconds.

After restoring the shared collector, the macOS build succeeded with the
system Bash, 33 tests passed in a separate build, and the user confirmed live
Canvas data from one game launched through Command Center. That did not validate
all games, RG DS Plus, or Windows.

See [Windows build and usage](../docs/WINDOWS.md), [macOS review](REVIEW.md),
and [shared contracts](shared/CONTRACTS.md).

On 2026-12-01, the rebuilt Windows core passed 25 native tests and the WinUI
project passed 6 tests. Python tests were excluded at the user's request.

The shared session CLI was also checked with a temporary directory junction:
it listed the real session and excluded the junction. Creating a symbolic-link
save required administrator privileges on this machine, so that case was not
verified with a real Windows link. The active-session and replaced-folder
guards passed their native tests.

On 2026-12-02, full and lite development package folders were prepared with
the same native executables and tracked workspace files. The full package
contains the Microsoft-signed App SDK runtime installer; lite omits it. An
isolated lite preview loaded its WinUI DLL from the installed shared runtime
and loaded no .NET runtime modules. Catalog and all six headless Workshop
profiles passed from the package without MSYS2 on PATH. No runtime installation
or clean-machine test was performed. First-run setup was subsequently implemented;
safe workspace updates remain separate work.

On 2026-12-02, Inno Setup development installers were built: Full was about
107 MiB and Lite about 6.3 MiB. A temporary per-user installation was upgraded
between variants and uninstalled; an external workspace fixture remained intact.
With a simulated missing runtime, Lite stopped before installing files and
reported that the full installer was needed.
The machine already had a compatible runtime, so the real runtime installation
path and a clean Windows installation have not yet been validated.

First-run workspace tests cover a local application data path, reuse of an
existing workspace, an unrelated existing folder, concurrent settings, and
recovery after settings cannot be saved. The Windows UI and native C++ test
suites passed; first-run still needs a clean-machine installation check.

The Windows PowerShell ROCKNIX build was run through Docker Engine in Ubuntu
WSL with ARM64 emulation. The renderer, console installer, console launcher,
and optional Linux CLI compiled and were identified as Linux ARM64 ELF files.

The subsequent build-parity changes add default unit-test execution (`-SkipTests`
opts out), `-Clean`/`-CleanOnly`, explicit artwork-tool selection for custom
UCRT64 paths, localized runtime diagnostics and automated package checks before
installer creation. Diagnostics tests and macOS regression tests were run on
macOS; the modified PowerShell flow and WinUI integration still need execution
on Windows. Package checks exercise the bundled CLI and both headless Workshop
entry points, not GUI launch or clean-machine runtime installation.

### Build-parity acceptance checks before merging

Keep `feature/windows-build-packaging-parity` open until these checks have
passed on Windows:

```powershell
.\scripts\build-windows.ps1 -Clean -Package
.\scripts\build-installer-windows.ps1 -Version 0.0.0-dev
.\scripts\build-rocknix.ps1 -Wsl
.\scripts\build-rocknix.ps1 -Wsl
```

- Confirm native and WinUI tests pass and both Full/Lite packages pass their
  automatic validation. Existing installer outputs are not overwritten; choose
  a new version or output directory when repeating installer creation.
- Confirm the second ROCKNIX build reuses compiled objects. The default remains
  two jobs; use `-Jobs 1` for lower-resource machines. Omit `-Wsl` when using
  a directly available Docker engine.
- Verify runtime diagnostic messages and the missing-core name in the UI.
- Test Full runtime installation and Lite's missing-runtime guidance on a
  clean Windows machine without the required runtime.

Record Windows results here before merging into `main`. macOS validation
does not establish that the PowerShell scripts or WinUI integration work.
The resulting binaries have not yet been tested on the console. Windows
Command Center deployment integration and release distribution remain pending.
