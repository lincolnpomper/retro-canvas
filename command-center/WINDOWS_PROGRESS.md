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
| Live game test | Isolated local sessions for enabled profiles | Experimental UI launcher supports the three configured GBA profiles, with a five-minute limit, copied ROM/save and per-game scale. Zero Mission was launched through the UI and the user confirmed live data; the original save hash remained unchanged. Broader game and lifecycle coverage and SNES sessions remain pending. |
| RetroArch | Configurable executable and cores | Configurable paths; the portable development build was tested. When neither path is configured, Windows suggests the first installation found in a limited set of standard and common portable locations. This does not establish compatibility or find custom Steam libraries. The current experimental launcher rejects the installed Steam build; broader Steam compatibility is deferred. |
| Sessions and captures | Session listing and Trash; Mac and console capture where available | The Windows UI lists sessions for the selected game, blocks active or uncertain sessions, and requests the Recycle Bin after confirmation. If Windows cannot recycle an item, the Shell is configured to warn before permanent deletion. A local-volume backend test reached the Recycle Bin and the dialog was checked with fixtures. The unavailable-bin warning and final UI operation remain unverified. Capture remains pending. |
| Requirements and diagnostics | Prerequisite checks and action-specific feedback | Partial validation and launch errors are displayed; a complete requirements screen and actionable diagnostics are pending. |
| Console tools | Mac app can deploy to and capture from the console | Windows Command Center integration is pending; do not infer console support from the Mac implementation. |
| Distribution | Mac app bundles its runtime and workspace; release signing remains a separate concern | Windows is a development preview requiring local tools and runtime. A self-contained GitHub Releases installer, installation/uninstallation, signing and clean-machine testing are pending. |

## Priorities

1. Complete safe workspace updates, with backup and recovery, and package a
   workspace template for use outside a development checkout.
2. Extend and validate game sessions, especially SNES; remove experimental
   limits only after lifecycle, isolation, errors and save preservation are tested.
3. Implement session listing, active-session protection, Recycle Bin and
   captures; improve requirements and error reporting.
4. Finish Windows appearance, responsiveness, accessibility and localization;
   package and validate an installer on a clean machine.
5. Improve RetroArch discovery and compatibility, including custom Steam libraries
   and the installed Steam build, without maintaining separate application cores.

## Shared and macOS follow-up

- The shared collector uses the original GBA/SNES profile checks again. The Windows-only verified session retains its own ROM verification and paced UDP requests. Rebuild and test live games on Mac, Windows and RG DS Plus before assuming behavior is preserved.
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

## Verification and references

Before the subsequent shared-core rollback, Windows native tests: 24 passed after the shared-core refactor; three Command
Center tests passed after the UI integration. Python-based checks were deferred
at the user's request. These historical results do not validate the current changes; rerun on Windows. The last real-game UI test used temporary settings and a
copy of the save; it does not validate a packaged build or the Steam launcher.

See [Windows build notes](windows/README.md), [macOS review](REVIEW.md),
[Command Center overview](README.md), [shared contracts](shared/CONTRACTS.md)
and the temporary [Windows handoff](../WINDOWS_HANDOFF_TEMP.md).
