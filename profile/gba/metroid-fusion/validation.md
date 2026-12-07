# Metroid Fusion (GBA, USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `ca33f4348c2c05dd330d37b97e2c5a69531dfe87` (unheadered).

- Live readings for energy, missiles and power bombs have been validated. Map and emulator pause retain values; menus, transitions and disconnect clear them.
- Power Bomb ammunition may be present before the ability is unlocked. The
  ammunition components were observed hidden while locked on macOS and the
  console, and visible with an unlocked save on macOS. The interpreter exposes
  `power_bombs_unlocked`. See [weapon flags](https://github.com/metroidret/mf/blob/cd6ffc8d10138ba19d485bddf93d39f02e3bf4fc/include/constants/samus.h) and [weapon selection](https://github.com/metroidret/mf/blob/cd6ffc8d10138ba19d485bddf93d39f02e3bf4fc/src/samus.c).
- Area, room, time, position and equipment flags are also available to the profile.
