# Pending work

## Yoshi's Island live support

- Implement an `interpreter.lua` for the SNES USA 1.0 profile after validating the game's memory values and states.
- Verify the stars conversion and changes to red coins, flowers and lives during gameplay. Check map, transitions, pause and death so the panel does not display unreliable values.
- Validate the game session and live panel on Windows and macOS. See the [current research and validation notes](../profile/snes/yoshis-island/validation.md).

## Optional live interpreters

- Make the Lua interpreter optional for game testing and live Canvas data. Games should be able to provide data directly from their profiles when no interpreter is needed; use an interpreter as an intermediate processing step when a game requires it. Validate both paths.

## Console ROM and save discovery

- Add settings for the console's ROM and save root directories, separate from local computer paths. For example, ROCKNIX may use `/storage/roms` and `/storage/roms/saves/retroarch`.
- When opening console deployment for a game without saved paths, search the configured system folders over SSH. Identify ROMs against the selected profile's SHA-1, including supported ZIP archives, and suggest a matching save by ROM basename. Avoid copying ROMs or saves to the computer merely to discover them.
- Pre-fill a single verified ROM and an unambiguous save candidate; let the user choose when several candidates exist. Keep paths editable, retain per-game and per-console choices, and allow manual entry if discovery fails or the console is unavailable. Opening the dialog must not deploy or alter files.
- Implement discovery and matching in shared C++ code, exposed through a suitable shared interface such as the CLI, so the macOS and Windows UIs use the same rules while retaining native presentation and settings. Windows console deployment itself is still pending; see [Windows progress](../command-center/WINDOWS_PROGRESS.md#console-deployment-and-preferences-pending-on-windows).
- Test both platforms and the real console, including spaces and Unicode in paths, multiple ROMs or saves, missing directories, connection failures, ZIP validation, and preservation of existing selections.
