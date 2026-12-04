# RetroArch communication investigation

Status: work in progress on `feature/rework-windows-communication-retroarch`.
The Windows launcher and shared collector have been tested interactively with
SNES and GBA games. The macOS launcher passes the verified session ROM and
process to the shared session reader using the existing UDP transport; the user
reports successful local SNES and GBA tests on macOS, but their details and
capture validation remain to be recorded. Linux/ROCKNIX has not yet been migrated to the session
contract. Do not treat this work as ready for deployment.

## Shared communication and session identity

The panel uses a shared C++ UDP reader and session collector for SNES and GBA.
The Windows launcher verifies the selected ROM and its session copy, chooses the
profile and core, and binds the session to the launched process and its verified
IPv4 loopback UDP endpoint. The panel checks the copied ROM and monitors the
process and endpoint. This is a practical trust model for local use, not proof
against hostile local software.

The collector does not use RetroArch's optional CRC to choose or authorize a
profile. It checks the expected core and content basename, and invalidates the
session when it observes a change or three consecutive communication failures
after a complete sample. A failed sample never publishes values; a successful
complete sample resets the failure count. A game or core change in the RetroArch menu requires a new session,
including changes that status cannot distinguish, such as content with the same
basename. Before the first complete sample, startup timeouts may be retried.
Reads are serialized to reduce dropped UDP replies.

## Memory read commands

The two commands are different ways to address memory, not a requirement that
every SNES or GBA core use a particular command:

- `READ_CORE_MEMORY` uses system addresses and the memory map exposed by the
  core. RetroArch's maintainers recommend it for general-purpose memory access.
- `READ_CORE_RAM` uses the RetroAchievements memory mapping. Availability and
  behavior can depend on RetroArch's build and how the mapping is initialized.

See the [RetroArch maintainers' explanation](https://github.com/libretro/RetroArch/issues/16392)
and the [network control interface documentation](https://docs.libretro.com/development/retroarch/network-control-interface/).

The shared `MemoryMapping` selects `READ_CORE_MEMORY` for GBA and
`READ_CORE_RAM` for SNES independently of the UDP transport. For SNES, it
translates addresses in the `0x7e0000` WRAM range to offsets in the latter
mapping and rejects reads outside that range. Both paths feed the same collector
and panel; the difference affects compatibility and address interpretation.
Tests with one core and build do not establish compatibility with all builds or
cores. Investigate whether `READ_CORE_MEMORY` can reliably read the required
SNES addresses with Snes9x and the intended RetroArch builds. If validated, it
could simplify the implementation; do not assume the two mappings are
interchangeable without testing.

## Windows evidence

An official Windows development build reporting RetroArch 1.22.2, Git commit
`a741ae4`, was tested with UDP bound to `127.0.0.1`. Its executable SHA-256 was
`8819f424b8126485efa52dadbccb6cb1048fda92a97ee6a7d38b7f33b356ef78`.
The version number alone is insufficient to identify a compatible build.

- **SNES / Snes9x / Super Mario World:** interactive gameplay reached LIVE;
  time and score changed and the coin count increased from 0 to 1. Sampling
  took approximately 0.67 seconds. The user accepted this delay for Windows
  development.
- **GBA / mGBA / Metroid: Zero Mission:** interactive gameplay reached LIVE;
  81 LIVE samples recorded changes in position and game time. Energy was 99
  in the first and last samples. The session ended normally and its save was
  retained in the session directory.
- A simulated local endpoint showed that an observed content-name change or a
  timeout cleared values and required a new session under the earlier Windows
  policy. The current policy tolerates up to two consecutive communication
  failures before invalidating a session. This does not establish
  detection of every real menu change, particularly with the same basename.
  A mismatched ROM was rejected by hash verification.

Six targeted checks passed after the last implementation revision:
`native-tests`, `udp-windows-tests`, `session-channel-windows-tests`,
`cli-windows-session-tests`, `native-research-preview`, and
`cli-validation-parity` (the last with `PYTHONUTF8=1`). In an earlier full
suite, `shared-settings-python` failed in this Windows environment because a
Bash `/c/...` path was interpreted by Windows Python as `C:/c/...`; that
failure remains unresolved.

## Additional Windows gameplay evidence

The user reports successful local Windows RetroArch and Canvas gameplay tests with
Fire Emblem (GBA) and a Mario game (SNES). The precise game editions, observed
panel values and capture behavior were not supplied with this
report and are not established by it.

## Remaining work

1. Further validate session evidence, captures and transport lifetime on macOS; migrate
   and validate Linux/ROCKNIX, including real-device performance and screens.
2. Validate real game/core changes and disconnections, including documented
   limits when a change cannot be observed through status.
3. Investigate `READ_CORE_MEMORY` for SNES and verify supported RetroArch builds
   and cores; retain correct address translation for each tested combination.
4. Review capture, diagnostics, and catalog paths under the new session
   contract. Do not restore CRC-based game selection.
