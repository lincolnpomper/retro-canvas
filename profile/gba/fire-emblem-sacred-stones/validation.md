# Fire Emblem: The Sacred Stones (GBA, USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `c25b145e37456171ada4b0d440bf88a19f4d509f` (unheadered).

- Read-only mGBA access identified the active allied unit; Ephraim's observed
  HP was 56/56, matching the game display. A Windows session displayed Seth at
  13/30 HP and updated when another unit was selected.
- The interpreter checks the active unit's state, pointer, identity and values.
  Base stats may differ from the game's totals when temporary bonuses apply.
  Experience 255 is displayed as `--`.
- The Workshop previews the layout with simulated data.
