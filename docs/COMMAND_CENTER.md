# Retro Canvas Command Center

The Command Center brings together game profiles, layout design, previews,
game testing, and screenshots. For platform setup and build instructions, see
[macOS](MACOS.md) or [Windows](WINDOWS.md).

## Workspace

The workspace holds the game profiles, layouts, images, and sample data used
by the app, as well as test sessions and screenshots. Choose its location in
Settings. The installed app creates a workspace from its bundled content when
needed; an existing workspace can also be selected.

When an installed app offers a workspace update, it backs up the previous
`profile` and `sample-data` folders under `.retro-canvas-backups` before
replacing them with the bundled versions. Restore any custom edits you want to
keep from the backup. Sessions, screenshots, and unrelated files are retained.
Close Workshop and game tests before updating. If an update fails, inspect the
reported backup before retrying. Use **Settings > Advanced > Update Workspace**
to check again after deferring an update.

## Design and test

Select a game to view its layout and available tools. Workshop shows the layout
with simulated data without starting RetroArch. The macOS app also provides a
visual layout editor; on Windows, edit the game files and preview them in
Workshop. The [Workshop guide](WORKSHOP.md) explains the layout and image
workflow, and the [component guide](../assets/COMPONENTS.md) covers layout
syntax and sizing.

For a live game test, configure RetroArch and its core, then select a compatible
ROM and optionally a save. Test sessions use copies of game files and do not
modify the original save. **Manage Test Sessions** lets you remove completed
sessions and their copies; active sessions are protected.

## Development and releases

[Building and releasing](BUILDING.md) covers build options, platform
dependencies, installers, and the release workflows. Shared CLI and app
interfaces are described in the [shared contracts](../command-center/shared/CONTRACTS.md).
