# Metroid Fusion (GBA, USA) — validation

Profile: [metroid-fusion.json](metroid-fusion.json). ROM SHA-1 refers to an unheadered image.
Observations apply to the stated environment; simulated tests do not prove live
support, and RetroArch UDP samples are not atomic.

- ROM SHA-1: `ca33f4348c2c05dd330d37b97e2c5a69531dfe87`; RetroArch 1.22.2 and mGBA on macOS.
- Real gameplay showed energy 499/499, missiles falling from 70 to 67, and power bombs 10/10. Map and RetroArch pause retained values; menu/transition and disconnect cleared stale values. Area, room, time, position and flags were read, but not all were independently compared with the game.
- Damage and energy recovery were not observed in that test. Other revisions and cores require their own validation.
