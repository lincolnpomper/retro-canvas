# Super Mario World (SNES, USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `6b47bb75d16514b6a476aa0c73a683a2a4c18765` (unheadered).

- Live gameplay, in-game pause and disconnect behavior have been observed.
- Live data was observed on Windows and on the RG DS Plus console, including
  changes to the coin count.
- Dragon Coins use WRAM `7E1422`, the game's level display counter. The value increases on collection, resets after death and restarts at one when the first coin is collected again. Emulator pause retains the count. This is not a persistent completion record.
- The game hides its Dragon Coin indicators at five or more while the raw value can continue increasing. `7E1420` is a separate internal counter.
- Live UDP sampling retains values during mushroom growth (`7E0071 = 2`) and flower growth (`7E0071 = 4`), including when the state changes during a sample. Cape growth uses state `3`, observed in gameplay; its corrected handling is covered by automated tests. Shrinking after damage uses state `1`. Retaining data during death (`7E0071 = 9`) and clearing it on return to the world map are covered by automated tests; live death validation is pending.
- Unknown transitions clear the panel.

## Pending validation: score

- The displayed score is ten times lower than the in-game score. In a Windows
  live gameplay capture, the game displayed `1400` while the Canvas displayed
  `140`. Investigate the score interpretation and verify the correction against
  gameplay before marking this as resolved.

## Dragon Coin display

The Dragon Coin count is available as numeric text. A designer can also use
separate images and catalog bindings for individual counts.
