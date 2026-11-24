# Yoshi's Island (SNES, USA 1.0) — validation

Profile: [yoshis-island.json](yoshis-island.json). ROM SHA-1 refers to an unheadered image.
Observations apply to the stated environment; simulated tests do not prove live
support, and RetroArch UDP samples are not atomic.

- ROM SHA-1: `c807f2856f44fb84326fac5b462340dcdd0471f8`; RetroArch 1.22.2 and Snes9x on macOS.
- Read-only WRAM access was observed. Mode `7E0118` changed across states; lives `7E0379` fell 3→2 after death, while deaths `7E037D` rose 0→1. Star counter `7E03B6` was 109 while the game displayed 10. Red coins `7E03B4` and flowers `7E03B8` remained zero.
- The test used a copied save labelled USA 1.1; RetroArch truncated it from 64 KiB to 32 KiB, and compatibility was not established. Star collection and rounding, red coin and flower changes, in-game pause, lifecycle guards and Super FX cartridge RAM need testing. The research-only profile is not loaded by the runtime.
