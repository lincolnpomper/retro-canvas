# Pending work

## Yoshi's Island live support

- Implement an `interpreter.lua` for the SNES USA 1.0 profile after validating the game's memory values and states.
- Verify the stars conversion and changes to red coins, flowers and lives during gameplay. Check map, transitions, pause and death so the panel does not display unreliable values.
- Validate the game session and live panel on Windows and macOS. See the [current research and validation notes](../profile/snes/yoshis-island/validation.md).

## Optional live interpreters

- Review whether game testing should be able to start without a Lua interpreter. Consider allowing the game to run while clearly indicating that live Canvas data is unavailable.
