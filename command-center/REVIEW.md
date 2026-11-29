# Command Center review

Review date: 2026-11-27. This document records the state observed during the
review; it is not a claim about later builds or installations.

The Command Center is a useful starting point for managing Retro Canvas work,
but it is currently closer to a developer tool than a designer-ready workflow.
The first priority is to make existing workflows reliable and understandable
before adding more features.

## Findings

### 1. Workshop and other actions

Capture Screens can run alongside a game session started by the Command Center.
Workshop can stay open while the user browses games, opens files, and runs
validation. The app allows one Workshop at a time and identifies the game it
opened. Further end-to-end testing with a
real game session remains necessary. See `macos/Sources/RetroCanvasCommandCenter.swift`,
`Center.run` and the game action buttons.

### 2. The package does not match its advertised macOS minimum

The reviewed app's `Info.plist` declares macOS 13, and its Swift executable has
a 13.0 deployment target. However, `otool -l` reported a minimum of 27.2 for
the bundled `retro-canvas` executable, 27.0 for the bundled Lua library, and
26.0 for SDL. The reviewed binaries were arm64 only. The package was unsigned
and not notarized.

The build now targets Apple Silicon and macOS 27.2 or newer, sets matching app
and installer requirements, and checks each bundled binary and its dependencies.
The local package remains ad-hoc signed, unsigned as an installer and not
notarized: no Developer ID signing identities were available on the build Mac.
The signed release path and installation on a second Mac remain unverified.
See `macos/build.sh`, `macos/BuildTools/BuildChecks.swift` and the build instructions.

### 3. Existing workspaces do not receive tool or game updates

On first launch the app copies a workspace into Documents. Later app updates do
not replace that copy. This protects user changes but also leaves scripts,
catalogs and games at their old versions. In the workspace inspected during
the review, `scripts/internal/settings.py` and `tests/test_shared_settings.py`
were absent, although they are included in the newer application template.
Some app actions use bundled scripts and others use workspace scripts, so
their versions can differ.

Separate app-owned tools and bundled game resources from user-editable work.
Provide an explicit, non-destructive update path for game resources; never
silently replace custom layouts or projects. Test upgrading an existing
workspace as well as a clean installation.

### 4. Tool dependencies need a clear setup flow

Workshop uses the bundled renderer, but validation and other commands require
Python 3. Mac screenshot normalization also invokes `swift`, which may require
Xcode Command Line Tools on a clean machine. Game testing needs RetroArch, the
matching core and a supported ROM; console deployment needs additional tools
and connectivity. The app now checks common prerequisites and disables affected
actions when missing. These checks do not validate ROM compatibility, core
architecture, or console connectivity.

Identify dependencies per action, provide a setup or diagnostics screen, and
give actionable errors. For designer workflows, consider bundling or replacing
the dependencies needed for validation and capture. Validate the experience on a
clean Mac. See `scripts/screenshot-retroarch-and-canvas-macos.sh`.

### 5. The selected game and ROM can differ

The Command Center now checks the ROM SHA-1 against the selected game's
profile before enabling Start. The launcher also requires the selected profile
and checks the copied ROM again. Filenames are not used to identify games.
End-to-end testing with real ROMs remains pending. See
`scripts/run-game-macos.sh` and `Center.startGame`.

### 6. Previous multi-project findings are deferred

The earlier review identified recovery issues for separately managed layout
projects and a mismatch when deploying them to the console. The Command Center
now uses a single active layout per game and no longer manages multiple
projects or themes. Previously created project files are preserved for manual
use. Revisit project management and deployment if theme support is added later.

### 8. Status and validation output need clearer explanations

The app displays raw process output and exit codes, which require technical
interpretation. It also labels games as having a preview based on the game ID
rather than a verified capability check.

Distinguish simulated and live game support, and present validation errors
with component names, positions and suggested corrections. Keep detailed logs
available for developers.

## Product direction

- Keep one active layout per game, with clear actions to open its files,
  preview and validate it. Theme selection is a future feature.
- Keep Workshop usable while the designer edits files in external editors.
- Group build, test, diagnostic and deployment commands as developer tools,
  leaving the main workflow focused on design.
- Consider sharing and local revisions after the single-layout workflow is
  dependable. The proposed `.rclayout` package is not implemented yet.
- Consider visual layout editing as a later step; it is not implemented today.

## Verification performed

- `ctest --test-dir build/native --output-on-failure`: 10 of 10 tests passed.
- The standalone Swift settings test passed.
- Before multi-project management was deferred, Swift project tests created,
  previewed and validated projects for all six games, and checked duplication,
  renaming and isolation of copied files. The current app uses one active
  layout per game.
- The test session and capture checks use fixtures or simulated data. No real
  game was started, no live console was accessed, and no end-to-end GUI click
  test was performed during this review.
- The executable installed in `/Applications` had a different SHA-256 from
  the reviewed build. Visual inspection of that installation would not
  necessarily reflect the latest code.

## Suggested order

1. Test Workshop and capture end to end with real game sessions and verify the
   one-Workshop workflow in the native interface.
2. Correct deployment targets, architecture coverage, dependencies and the
   installation/update model; test on a clean Mac.
3. Make validation results, status and file actions clearer for designers.
4. Implement project export/import and review, then consider local revisions
   and a visual layout editor.
