# Shared code next steps

Remove duplicate rules and make macOS and Windows agree on behavior without
replacing their native interfaces. Prefer existing C++ code behind
`retro-canvas-cli` and structured responses over adding another executable or
linking SwiftUI directly to C++.

| Priority | What to share | What stays native | Status |
| --- | --- | --- | --- |
| 1. ROM verification | Both apps use `rom identify --expected GAME --json`. Verify only the selected profile when `--expected` is supplied; search the catalog only when no game is specified. | File pickers and error presentation. | Implemented; Windows builds and native tests passed; interactive acceptance checks remain. |
| 2. Game catalog | Both apps use `catalog --json` and `profile/index.json` for membership. Missing files leave games visible with warnings. Detailed validation runs for the selected game and action, including Workshop-only profiles. | Sorting, filtering and navigation. | Implemented; Windows builds and native tests passed; interactive acceptance checks remain. |
| 3. Settings and game preferences | Both formats now share C++ parsing, validation and updates. Keep existing file formats and preserve unrelated entries when saving. | Settings location, RetroArch discovery and filesystem-specific atomic writes. | Implemented; Windows builds and native tests passed; interactive acceptance checks remain. |
| 4. Saved sessions | Reuse the shared read-only session discovery and save detection. Preserve Windows protections against junctions and other reparse points. | Process status, directory identity checks and native Trash or Recycle Bin operations. Recheck before moving. | Implemented; Windows builds and native tests passed; interactive acceptance checks remain. |
| 5. Workspaces and prerequisites | Share required-resource and workspace-version checks first. Consolidate installation and updates only after defining compatible staging, backup and recovery behavior. | Folder pickers, filesystem operations and change notifications. | Pending. |

## Console runtime distribution and ROCKNIX deployment

- Provide the Linux ARM64 console executables to ordinary users of both macOS
  and Windows, either bundled with the Command Center installer or available
  as versioned GitHub Releases downloads. Decide and implement the distribution
  approach, including version compatibility and missing-artifact feedback, so
  users do not have to build the binaries or install Docker or Python.
- Keep the deployment action explicitly ROCKNIX-specific in both interfaces,
  even if the distributed Linux ARM64 binaries also support other systems. The
  existing macOS deploy flow and the pending Windows implementation should use
  shared deployment logic where practical and retain native UI. Validate the
  complete installation flow on ROCKNIX from both platforms.

## ROM verification on Windows

Rebuild `retro-canvas-cli.exe` and the WinUI app using the
[Windows build instructions](../windows/README.md). Run `cli-rom-tests` in
`build/native`, then check the ROM picker in a disposable workspace:

- A matching ROM is accepted even if an unrelated game's `profile.json` is
  malformed.
- A ROM for another game or revision is rejected, and an existing preference
  is left unchanged.
- A malformed selected profile is rejected. Its failure must not save a new
  preference.

## Catalog verification on Windows

Rebuild both the CLI and the WinUI app and run `cli-catalog-tests`. In a
disposable workspace, remove the sample file for an indexed game. The game
should remain in the sidebar with a warning and Workshop should be unavailable.
Restore the file and verify the selected card recovers. Also verify that an
unindexed profile does not appear and that a structurally broken layout stays
listed but produces a validation report when selected.

## Saved session verification on Windows

Rebuild the CLI and the WinUI app. Run `cli-sessions-tests`, `session-list-tests`
and `session-recycle-tests`. In a disposable session directory, verify that a
valid session folder for the selected game appears, a junction with a valid
session name does not appear, and a linked `.srm` is not counted as a save.
Verify that an active session or a folder replaced after listing cannot be
moved to the Recycle Bin.
