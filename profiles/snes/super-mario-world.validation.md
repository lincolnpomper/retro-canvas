# Super Mario World (SNES, USA) — validation

Profile: [super-mario-world.json](super-mario-world.json). ROM SHA-1: `6b47bb75d16514b6a476aa0c73a683a2a4c18765` (unheadered).

- Live gameplay, in-game pause and disconnect behavior have been observed.
- Dragon Coins use WRAM `7E1422`, the game's level display counter. The value increases on collection, resets after death and restarts at one when the first coin is collected again. Emulator pause retains the count. This is not a persistent completion record.
- The game hides its Dragon Coin indicators at five or more while the raw value can continue increasing. Counts of five or more, other levels, in-game pause, midpoint and level completion have not been validated for this counter. `7E1420` is a separate internal counter.
- The canvas retains live values during mushroom growth (`7E0071 = 2`) and shrinking after damage (`7E0071 = 1`). Death and return to the world map clear the values. The death state (`9`) has simulated coverage but was not independently captured as raw memory.
- Other power-up animations, Luigi and broader transition behavior have not been validated in real gameplay. Unknown transitions clear the panel.

## Designer limitation

The Dragon Coin count is available as numeric text, but the layout system does
not automatically repeat a sprite for each collected coin. A designer can use
a separate image for each count, but that requires individual images and catalog
bindings. Reusable count-based sprite slots remain future work.
