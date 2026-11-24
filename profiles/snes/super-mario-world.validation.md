# Super Mario World (SNES, USA) — validation

Profile: [super-mario-world.json](super-mario-world.json). ROM SHA-1 refers to an unheadered image.
Observations apply to the stated environment; simulated tests do not prove live
support, and RetroArch UDP samples are not atomic.

- ROM SHA-1: `6b47bb75d16514b6a476aa0c73a683a2a4c18765`; RetroArch and Snes9x on macOS.
- Initial gameplay in Yoshi's house showed five lives, zero coins and score, and a zero timer. The in-game pause flag and disconnect behavior were observed.
- Dragon Coins: on 24 November 2026, a new-game session on macOS using RetroArch 1.22.2 and Snes9x read WRAM `7E1422` changing `0 → 1 → 2` as Dragon Coins were collected in level `0x2A`. The companion published the same sequence. After a death, it cleared the values during the transition and a fresh attempt began at zero. RetroArch pause retained the count of two. The run started without a supplied save and used isolated session storage.
- The pinned source identifies `7E1422` as the level display counter and separately identifies `7E1420` as another internal counter. The displayed companion value is the raw level counter; it is not a persistent completion record. The original HUD hides its indicators at five or more, while the raw value can continue increasing. Five or more coins, other levels, in-game pause, midpoint and level completion were not observed in this run.
- Score increments, power-ups and Luigi have not been validated in real gameplay. Broader conversions and guards have simulated coverage.

## Designer limitation

The Dragon Coin count is available as numeric text, but the layout system does
not automatically repeat a sprite for each collected coin. A designer can use
a separate image for each count, but that requires individual images and catalog
bindings. Reusable count-based sprite slots remain future work.
