# Windows Command Center progress

Review date: 2026-11-30. This is a snapshot of the development checkout,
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
| Settings and workspace | Settings, first-run workspace creation and managed updates with backups | Settings can switch an existing workspace or create a new designer workspace in a nonexistent folder after confirmation, copying profiles and Workshop data from the development repository. Creation uses a staging folder and refuses existing destinations and source links; the UI and Workshop were checked with temporary settings. Updates, backups, recovery and a packaged workspace template remain pending. |
| ROM, save and scale | Per-game selection and saved preferences | Extracted ROMs are checked against the selected game before saving; save selection and scale persist. Matching and mismatched ROMs and preference editing were checked with temporary settings. ZIP selection in this flow is not implemented. |
| Live game test | Isolated local sessions for enabled profiles | Experimental UI launcher supports Fire Emblem: The Sacred Stones, Metroid Fusion, and Metroid: Zero Mission, with a five-minute limit. Broader game and lifecycle coverage and SNES sessions remain pending. |
| RetroArch | Configurable executable and cores | Configurable paths; the portable development build was tested. When neither path is configured, Windows suggests the first installation found in a limited set of standard and common portable locations. This does not establish compatibility or find custom Steam libraries. The current experimental launcher rejects the installed Steam build; broader Steam compatibility is deferred. |
| Sessions and captures | Session listing and Trash; Mac and console capture where available | The Windows UI lists sessions for the selected game, blocks active or uncertain sessions, and requests the Recycle Bin after confirmation. If Windows cannot recycle an item, the Shell is configured to warn before permanent deletion. A local-volume backend test reached the Recycle Bin and the dialog was checked with fixtures. The unavailable-bin warning and final UI operation remain unverified. Capture remains pending. |
| Requirements and diagnostics | Prerequisite checks and action-specific feedback | Partial validation and launch errors are displayed; a complete requirements screen and actionable diagnostics are pending. |
| Console tools | Mac app can deploy to and capture from the console | Windows Command Center integration is pending; do not infer console support from the Mac implementation. |
| Distribution | Mac app bundles its runtime and workspace; release signing remains a separate concern | Windows is a development preview requiring local tools and runtime. A self-contained GitHub Releases installer, installation/uninstallation, signing and clean-machine testing are pending. |

## Workshop validation follow-up

- **Already in source; rebuild and verify on Windows.** The shared CLI now
  reports multiple independent structural layout errors in a single run.
  The WinUI report reader already lists each `invalid_layout` issue as
  `path: message`. Rebuild both the CLI (`build/native/retro-canvas-cli.exe`)
  and Command Center using the [Windows build instructions](windows/README.md).
  There is no separate validator to port. See the
  [validation contract](shared/CONTRACTS.md) for report fields and exit codes.
- **Still to port: show validation warnings in the Workshop card.** Show an
  expandable **Layout issues found** or **Layout validation unavailable**
  notice below the Workshop controls, with a warning icon and readable text.
  Keep the full diagnostic list available without turning Command Center into
  an editor. Show nothing while waiting, validating, or after a clean result.
  Omit **Layout valid**, **Last checked**, and **No ROM required**; Workshop
  should still be usable without a ROM. Keep automatic validation on selection
  and relevant file changes. Remove **Validate now** from the normal workflow;
  retain a manual retry if Windows file monitoring is unavailable, since it is
  currently the fallback.
- **Acceptance check.** In a test workspace, save a Fire Emblem layout with
  several independent invalid fields and confirm that all reported paths appear
  in one warning. Restore the layout and confirm the warning clears without
  clicking a button. Check separately that an unavailable CLI or file watcher
  is not presented as a clean layout.

## Shared ROM verification follow-up

The Windows ROM picker already calls `rom identify --expected GAME --json`.
The shared CLI now checks only that profile. Rebuild both Windows targets and
follow the [ROM acceptance checks](shared/NEXT_STEPS.md#rom-verification-on-windows).
This change has not been built or run on Windows.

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

The Windows build and UI behavior have not yet been verified.

## Priorities

1. Complete safe workspace updates, with backup and recovery, and package a
   workspace template for use outside a development checkout.
2. Extend and validate game sessions, especially SNES; remove experimental
   limits only after lifecycle, isolation, errors and save preservation are tested.
3. Verify Recycle Bin behavior end to end, including when recycling is
   unavailable; implement captures and improve requirements and error reporting.
4. Finish Windows appearance, responsiveness, accessibility and localization;
   package and validate an installer on a clean machine.
   The initial distribution target is a Windows 11 `.exe` installer from GitHub
   Releases, bundling the CLI and assets and handling runtime dependencies without
   developer tools or Python. MSIX is not required for this stage.
5. Improve RetroArch discovery and compatibility, including custom Steam libraries
   and the installed Steam build, without maintaining separate application cores.

## Shared and macOS follow-up

- The shared collector uses the original GBA/SNES profile checks again. No new
  `runtime` profile configuration is required. The Windows-only adapter uses
  `windows_retroarch_session` for core IDs, ROM address, extension and core
  filename, and retains paced UDP requests. Rebuild and test live games on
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
  the Windows settings dialog displayed the local portable installation. Discovery
  of custom Steam libraries, compatibility checks and macOS discovery remain pending.
- Existing Lua interpreters transform snapshots collected by C++; they do not
  issue memory requests. Runtime read and identity settings follow the existing GBA/SNES rules.

## Verification history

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

See [Windows build and usage](windows/README.md), [macOS review](REVIEW.md),
and [shared contracts](shared/CONTRACTS.md).
