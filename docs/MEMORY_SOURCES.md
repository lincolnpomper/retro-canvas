# Memory profile sources

Profiles in `profile/` record source URLs, revisions, ROM identities and memory
fields. These are game- and revision-specific: identify the ROM by hash and
validate addresses, core mapping, menus, transitions, pause and save states
before enabling a profile. Current profiles target USA releases, including the combined Japan/USA Super
Metroid ROM; other regions and revisions require separate validation. Symbols, structure offsets and bus addresses
are distinct, and offsets from a reimplementation are not automatically valid
RetroArch addresses. See [the generated GBA catalog](MEMORY_CATALOG.md).

Research sources include:

- GBA: [Fusion/Zero Mission](https://github.com/biosp4rk/mf-zm-info),
  [Pokémon Emerald](https://github.com/pret/pokeemerald),
  [FireRed/LeafGreen](https://github.com/pret/pokefirered),
  [Ruby/Sapphire](https://github.com/pret/pokeruby),
  [Ironmon Tracker](https://github.com/besteon/Ironmon-Tracker),
  [Minish Cap](https://github.com/zeldaret/tmc), and [Sonic Advance](https://github.com/SAT-R/sa2).
- SNES: [Super Metroid disassembly](https://github.com/InsaneFirebat/sm_disassembly),
  [Super Metroid reimplementation](https://github.com/snesrev/sm),
  [Super Mario World](https://github.com/snesrev/smw),
  [A Link to the Past](https://github.com/snesrev/zelda3), and
  [Final Fantasy VI](https://github.com/everything8215/ff6).

Research sources are not evidence of gameplay validation or permission to
redistribute their content. Keep local reference copies and their manifest outside the project and public
package. When a local manifest is available, pass its directory explicitly:

```sh
./build/native/retro-canvas-cli --workspace "$PWD" memory-references --directory /path/to/memory-references
./build/native/retro-canvas-cli --workspace "$PWD" memory-references --directory /path/to/memory-references --verify
```

The binary CLI downloads references using `curl`. To prepare Metroid profiles without replacing the workspace files, use `retro-canvas-cli --workspace /absolute/workspace memory-import --source /path/to/mf-zm-info --output-dir /path/to/new-output`. The output folder must not already exist. Review and integrate the generated files manually. This research checkout is not required
to build or run Retro Canvas.

For Super Metroid, Snes9x `READ_CORE_RAM` uses the SNES WRAM bus address minus
`0x7E0000` within 128 KiB. The tested Japan/USA ROM has SHA-1
`da957f0d63d14cb441d215462904c4fa8519c613` and CRC32 `d63ed5f8`.

## Yoshi's Island (SNES research only)

The local unheadered 2 MiB ROM matches NTSC-USA 1.0, SHA-1
`c807f2856f44fb84326fac5b462340dcdd0471f8`, CRC32 `d138f224`. The
[disassembly README](https://github.com/brunovalads/yoshisisland-disassembly/blob/fb79f7994fb19146de35c02fb98fee8af5877372/README.md)
identifies the target and SHA-1. Its `disassembly/vars/ram_vars.asm` at that
revision identifies the symbols recorded in `profile/snes/yoshis-island/profile.json`;
the [WRAM map](https://github.com/brunovalads/yoshisisland-disassembly/wiki/WRAM-Map)
describes the 16-bit fields and game mode. No upstream code or graphics were
copied; the repository has no explicit license file, so reuse requires separate
permission or review.

The candidates are mode `7E0118`, lives `7E0379`, red coins `7E03B4`, star
counter times ten `7E03B6`, and flowers `7E03B8`. An isolated macOS
RetroArch/Snes9x session confirmed read-only WRAM access using bus address minus
`7E0000` and observed a life lost and a displayed star value. See
[the validation summary](../profile/snes/yoshis-island/validation.md) for
exact observations and limits. Collecting red coins, flowers and stars, star
rounding across values, lifecycle guards and game pause still require testing.
Yoshi's Island also uses Super FX cartridge RAM; its mapping through the selected
core and network command has not been verified and must not be assumed to follow
WRAM. The research profile has no interpreter and is therefore ignored by the runtime; the
Workshop sample data is simulated. A live interpreter must be added
only after read-only probing and lifecycle validation with an isolated save.

Profiles are stored under `profile/<system>/<game>/`; IDs use `<system>-<game>`.
