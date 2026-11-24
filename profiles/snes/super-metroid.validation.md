# Super Metroid (SNES, Japan/USA) — validation

Profile: [super-metroid.json](super-metroid.json). ROM SHA-1 refers to an unheadered image.
Observations apply to the stated environment; simulated tests do not prove live
support, and RetroArch UDP samples are not atomic.

- ROM SHA-1: `da957f0d63d14cb441d215462904c4fa8519c613`; RetroArch 1.22.2 and Snes9x on macOS and ROCKNIX.
- On macOS, energy 99/99 in Ceres matched the HUD; area, room and coordinates were read, and RetroArch pause retained data. On ROCKNIX, a session observed missiles 230→228, supers 50→49 and power bombs 50→49, map entry and return, RetroArch pause and disconnect clearing the sample.
- Energy changes from damage, physical controls and exit behavior still need validation. Individual sessions did not cover every transition or field.
