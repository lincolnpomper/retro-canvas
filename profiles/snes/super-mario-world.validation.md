# Super Mario World (SNES, USA) — validation

Profile: [super-mario-world.json](super-mario-world.json). ROM SHA-1 refers to an unheadered image.
Observations apply to the stated environment; simulated tests do not prove live
support, and RetroArch UDP samples are not atomic.

- ROM SHA-1: `6b47bb75d16514b6a476aa0c73a683a2a4c18765`; RetroArch and Snes9x on macOS.
- Initial gameplay in Yoshi's house showed five lives, zero coins and score, and a zero timer. The in-game pause flag and disconnect behavior were observed.
- Dragon Coins: on 24 November 2026, a new-game session on macOS using RetroArch 1.22.2 and Snes9x read WRAM `7E1422` changing `0 → 1 → 2` as Dragon Coins were collected in level `0x2A`. The companion published the same sequence. After a death, it cleared the values during the transition and a fresh attempt began at zero. RetroArch pause retained the count of two. The run started without a supplied save and used isolated session storage.
- The pinned source identifies `7E1422` as the level display counter and separately identifies `7E1420` as another internal counter. The displayed companion value is the raw level counter; it is not a persistent completion record. The original HUD hides its indicators at five or more, while the raw value can continue increasing. Five or more coins, other levels, in-game pause, midpoint and level completion were not observed in this run.
- On 24 November 2026, a separate RetroArch/Snes9x session loaded a copied save state before a mushroom. Four consecutive readings during growth reported `player_state` 2 with `LIVE`, five lives and one coin; normal gameplay resumed afterward. Following a lost life, the panel cleared and a captured game frame confirmed the overworld. The transition to `player_state` 9 was not independently captured as raw memory in this run; its interpretation also has simulated coverage.
- The pinned source identifies `7E0071 = 1` as the animation after damage shrinks powered-up Mario; the interpreter now accepts it. This change has simulated coverage and awaits a live gameplay check. Death (`9`) and unknown transitions remain excluded.
- Other power-up animations, Luigi and broader transition behavior have not been validated in real gameplay. Unknown transitions clear the panel.

## Designer limitation

The Dragon Coin count is available as numeric text, but the layout system does
not automatically repeat a sprite for each collected coin. A designer can use
a separate image for each count, but that requires individual images and catalog
bindings. Reusable count-based sprite slots remain future work.
