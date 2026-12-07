# Super Metroid (SNES, Japan/USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `da957f0d63d14cb441d215462904c4fa8519c613` (unheadered).

- Live readings for energy, missiles, super missiles and power bombs have been validated.
- Area, room and coordinates are readable. Area names follow the area-index table in the pinned disassembly. Map entry and return, emulator pause and disconnect behavior have been observed; pause retains data and disconnect clears it.
- A read-only session observed game mode 11 during a room transition, with energy and missiles stable while the room pointer changed. The transition hold is bounded and covered by simulated tests.
