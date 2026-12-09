# Super Mario World (SNES, USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `6b47bb75d16514b6a476aa0c73a683a2a4c18765` (unheadered).

- Live gameplay, in-game pause and disconnect behavior have been observed.
- Live data was observed on Windows and on the RG DS Plus console, including
  changes to the coin count.
- Dragon Coins use WRAM `7E1422`, the game's level display counter. The value increases on collection, resets after death and restarts at one when the first coin is collected again. Emulator pause retains the count. This is not a persistent completion record.
- The game hides its Dragon Coin indicators at five or more while the raw value can continue increasing. `7E1420` is a separate internal counter.
- The canvas retains live values during mushroom growth (`7E0071 = 2`) and shrinking after damage (`7E0071 = 1`). Death and return to the world map clear the values.
- Unknown transitions clear the panel.

## Pending validation: score

- The displayed score is ten times lower than the in-game score. In a Windows
  live gameplay capture, the game displayed `1400` while the Canvas displayed
  `140`. Investigate the score interpretation and verify the correction against
  gameplay before marking this as resolved.

## Dragon Coin display

The Dragon Coin count is available as numeric text. A designer can also use
separate images and catalog bindings for individual counts.
