# Super Mario World (SNES, USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `6b47bb75d16514b6a476aa0c73a683a2a4c18765` (unheadered).

- Live gameplay, in-game pause and disconnect behavior have been observed.
- Live data was observed on Windows and on the RG DS Plus console, including
  changes to the coin count.
- Dragon Coins use WRAM `7E1422`, the game's level display counter. The value increases on collection, resets after death and restarts at one when the first coin is collected again. Emulator pause retains the count. This is not a persistent completion record.
- The game hides its Dragon Coin indicators at five or more while the raw value can continue increasing. `7E1420` is a separate internal counter.
- Live UDP sampling retains values during mushroom growth (`7E0071 = 2`) and flower growth (`7E0071 = 4`), including when the state changes during a sample. Cape growth uses state `3`, observed in gameplay; its corrected handling is covered by automated tests. Shrinking after damage uses state `1`. Retaining data during death (`7E0071 = 9`) and clearing it on return to the world map are covered by automated tests; live death validation is pending.
- Unknown transitions clear the panel.
- Mario's score uses the three-byte little-endian value at `7E0F34`, in units
  of ten points; Luigi's corresponding value begins at `7E0F37`. The
  [game disassembly](https://github.com/IsoFrieze/SMWDisX/blob/30643c7595a7d097d731de69476f8059c7cf98c3/bank_02.asm)
  documents score increments in those units. In an isolated Snes9x gameplay
  session, Mario's score rose from zero to 100 stored units; the game and
  corrected Canvas both displayed 1000 points. Luigi's score conversion and
  the maximum stored value are covered by automated tests, not live gameplay.

## Dragon Coin display

The Dragon Coin count is available as numeric text. A designer can also use
separate images and catalog bindings for individual counts.
