# Yoshi's Island (SNES, USA 1.0) — validation

Profile: [profile.json](profile.json). ROM SHA-1: `c807f2856f44fb84326fac5b462340dcdd0471f8` (unheadered).

- Read-only WRAM access has been observed. Mode `7E0118` changes across states; lives `7E0379` and deaths `7E037D` change after death.
- Star counter `7E03B6` can differ from the displayed value: raw `109` corresponded to `10` displayed.
- The Workshop uses simulated data for this designer scaffold.
