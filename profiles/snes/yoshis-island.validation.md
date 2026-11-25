# Yoshi's Island (SNES, USA 1.0) — validation

Profile: [yoshis-island.json](yoshis-island.json). ROM SHA-1: `c807f2856f44fb84326fac5b462340dcdd0471f8` (unheadered).

- Read-only WRAM access has been observed. Mode `7E0118` changes across states; lives `7E0379` and deaths `7E037D` change after death.
- Star counter `7E03B6` can differ from the displayed value: raw `109` corresponded to `10` displayed. Star collection and rounding remain unvalidated.
- Changes to red coins `7E03B4` and flowers `7E03B8`, in-game pause, lifecycle guards and Super FX cartridge RAM need validation.
- Save compatibility between USA 1.0 and 1.1, including 64 KiB and 32 KiB save sizes, is unconfirmed. The research-only profile is not loaded by the runtime.
