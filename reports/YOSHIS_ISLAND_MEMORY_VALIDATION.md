# Yoshi's Island memory validation

## Environment

- Unheadered USA 1.0 ROM, SHA-1 `c807f2856f44fb84326fac5b462340dcdd0471f8`, CRC32 `d138f224`; RetroArch 1.22.2, macOS, installed Snes9x libretro core.
- Read-only network commands `GET_STATUS` and `READ_CORE_RAM`, with WRAM offset equal to the SNES bus address minus `0x7E0000`. RetroArch reported 128 KiB of system RAM and 32 KiB of SRAM. No Super FX cartridge-RAM mapping was tested.
- The isolated session used a copy of a locally available save labelled USA v1.1. RetroArch warned that the 64 KiB save was truncated to 32 KiB. It reached a world 6 map and a level; compatibility and save contents were not validated. The source save was not modified. Captures, replay, raw observations and logs remain under `local/runs/yoshi-validation/`, excluded from publication.

## Observations

- `7E0118` (u16 little-endian) read `0x000A` at a menu/transition, `0x000F` in a level, and `0x0011` during the death transition. Other modes were observed too. A complete game-state guard is not established.
- `7E0379` (documented u16 lives) changed from `03 00` to `02 00` after Yoshi died; simultaneously `7E037D` (documented u16 deaths) changed from `00 00` to `01 00`. The life count was not independently compared against a visible lives display.
- `7E03B6` read `6D 00` (109) in gameplay while the star counter visibly showed 10. This agrees with the documented scale of ten and integer division for that observation; collecting stars, other displayed values, fractional transitions and edge cases were not tested.
- `7E03B4` (red coins) and `7E03B8` (flowers) both remained `00 00`; no collection event was observed and their semantics are not verified by this run.
- The RetroArch pause command changed status from `PLAYING` to `PAUSED`, with the sampled mode and counters unchanged. This did not test the game's own pause menu. Mode and counters can persist in transitions, so they must not be exposed without appropriate guards.

The runtime intentionally ignores this research profile. A dedicated interpreter and further collection, state-transition, game-pause and disconnect tests are needed before enabling live data.
