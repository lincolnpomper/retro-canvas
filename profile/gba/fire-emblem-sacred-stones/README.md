# Fire Emblem: The Sacred Stones — experimental designer package

This package provides a starting layout for an active allied unit's HP, level,
experience and base stats. Workshop values are simulated. Live support is
experimental: selecting a unit can show real values; the display clears when
the unit is not actively selected. See [validation status](validation.md) for
observed behavior and remaining limitations.

From the project root, preview without a ROM:

```sh
./scripts/workshop.sh gba-fire-emblem-sacred-stones --scale 2
```

Edit `workshop/sample-data/gba/gba-fire-emblem-sacred-stones.json` to try different values. See the [component catalog](components.md), [Workshop guide](../../../docs/WORKSHOP.md), and [validation status](validation.md).

To run the experimental layout alongside the game on macOS:

```sh
./scripts/run-game-macos.sh "${ROMS_GBA}/Fire Emblem - The Sacred Stones (U)(TrashMan).gba" --save "${RETRO_CANVAS_TEST_SAVES}/gba/fire-emblem-sacred-stones/zophar-36346/test.srm" --game-scale 2
```
