# Pending work

## Yoshi's Island live support

- Implement an `interpreter.lua` for the SNES USA 1.0 profile after validating the game's memory values and states.
- Verify the stars conversion and changes to red coins, flowers and lives during gameplay. Check map, transitions, pause and death so the panel does not display unreliable values.
- Validate the game session and live panel on Windows and macOS. See the [current research and validation notes](../profile/snes/yoshis-island/validation.md).

## Optional live interpreters

- Make the Lua interpreter optional for game testing and live Canvas data. Games should be able to provide data directly from their profiles when no interpreter is needed; use an interpreter as an intermediate processing step when a game requires it. Validate both paths.
