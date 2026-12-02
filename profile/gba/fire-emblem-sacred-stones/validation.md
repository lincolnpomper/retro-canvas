# Fire Emblem: The Sacred Stones (GBA, USA) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `c25b145e37456171ada4b0d440bf88a19f4d509f` (unheadered).

- Read-only mGBA access returned a null active-unit pointer during startup and
  a pointer to EWRAM after an allied unit was selected. Ephraim's observed HP
  bytes were 56/56, matching the game display. Level and the other base stats
  have not yet been independently compared with the game's status screen.
- The active pointer can persist after selection ends. The experimental
  interpreter requires the unit's hidden/action state bit and rejects invalid
  pointers, identities and values; lifecycle behavior across menus, transitions,
  enemy turns and battle animations needs further validation. Base stats may
  differ from the game's totals when temporary bonuses apply.
- HP changes, selection of multiple units, game pause, disconnection, and stale
  or changed data during reads still need gameplay verification. The Workshop
  uses simulated data. Experience 255 is rendered as `--`.
