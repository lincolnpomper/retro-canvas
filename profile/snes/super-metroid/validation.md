# Super Metroid (SNES, Japan/USA) — validation

Profile: [super-metroid.json](profile.json). ROM SHA-1: `da957f0d63d14cb441d215462904c4fa8519c613` (unheadered).

- Live readings for energy, missiles, super missiles and power bombs have been validated.
- Area, room and coordinates are readable. Area names follow the area-index table in the pinned disassembly; not all names have been checked against live gameplay. Map entry and return, emulator pause and disconnect behavior have been observed; pause retains data and disconnect clears it.
- A read-only session observed game mode 11 during a room transition, with energy and missiles stable while the room pointer changed. The transition hold is bounded and covered by simulated tests; the updated behavior still needs live validation.
- Energy changes from damage, physical controls and exit behavior still need validation. Not every transition or field has been validated.
