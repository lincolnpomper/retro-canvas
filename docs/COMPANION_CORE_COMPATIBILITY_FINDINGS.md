# Companion core compatibility findings

These are preliminary observations, not a support matrix or an end-to-end
validation. The investigation and implementation plan is in
`COMPANION_CORE_COMPATIBILITY_PLAN.md`.

## macOS private-pipe probe — 2026-12-04

- macOS 27.2.1 (26B131), arm64; installed RetroArch 1.22.2, Git
  `69a4f0ea`, built Nov 20 2025. Executable SHA-256:
  `ed90b54434a2899de0ddbfed59f335255fb462c8691bd970a1a761ebb5656d65`.
- mGBA core SHA-256:
  `2f8ae1c17db9fcce1ed9d73fc93e461e7475f346a999d46b4903dd7197b09bdf`;
  installed info file reports `0.10-dev`. Fire Emblem: The Sacred Stones,
  profile CRC32 `a47246ae`.
- Snes9x core SHA-256:
  `1143f14ceac6be6e94f78ab16270590bc415532f200db1f7fece66994b4ce3d5`;
  installed info file reports `1.61`. Super Metroid, profile CRC32 `d63ed5f8`.
  Info file versions do not independently establish the binary build version.
- Each probe launched a separate process with a copied ROM, a temporary config
  and temporary save, state, system and screenshot directories. No original save
  was supplied. The source ROM hash was unchanged after each probe. The config
  enabled stdin commands and disabled network commands. `lsof` reported no UDP
  endpoint for either process at the time checked; this is a point-in-time
  observation, not proof of all behavior over the session lifetime.
- Newline-terminated `GET_STATUS` and memory commands produced newline-terminated
  stdout responses. GBA `READ_CORE_MEMORY 080000a0 32` returned the ROM header.
  SNES `READ_CORE_RAM 0 16` returned bytes; `READ_CORE_MEMORY 808000 16`
  returned `-1 no memory map defined`. Both statuses included CRC. The Snes9x
  process also wrote `Map_LoROMMap` to stdout before the status response, so
  stdout cannot be assumed to contain protocol responses alone.
- `SCREENSHOT` produced no stdout response in the observation window. The
  resulting capture was not verified. Both processes were terminated by the
  probe; graceful shutdown was not established. The test did not check
  contentless mode, fragmented output, concurrency, in-game changes, the panel,
  identity invalidation, or source save hashes. It is not a feasibility pass.

Windows, console and direct-attach validation remain outstanding. In
particular, these results do not establish a running-content identity method
for SNES without CRC or justify changing an existing support claim.

## Stable source-tag comparison — 2026-12-04

Calling `retro_get_system_info` on the installed binaries reports mGBA
`0.11-dev 6dce57e` and Snes9x `1.63 185488c`. These values describe what the
binaries report; the info-file display versions above are not their versions.

The latest upstream releases found were mGBA 0.10.5 and Snes9x 1.63. Their
macOS release downloads were not identified as standalone macOS libretro core
binaries. For an isolated comparison, the libretro cores were built locally
from the official source tags, without replacing either installed core:

- mGBA tag 0.10.5, commit `26b7884bc25a5933960f3cdcd98bac1ae14d42e2`;
  core reports `0.10.5`, SHA-256
  `8af3e353018dfd421c374f2f7594425c02f1f619523e3fabb4005a0ddf693d7b`.
  The core target built, but the overall default CMake build failed later on
  an unrelated bundled libpng target missing `fp.h`; this is a local build,
  not an official prebuilt binary.
- Snes9x tag 1.63, commit `921f9f7b83660eb44ad263022a57a4a029057c37`;
  core reports `1.63 921f9f7`, SHA-256
  `bd0a450838e4219daef1a1d9ab651bdeaab2f1b7561ab623b74528ba24a08bef`.

Repeating the private-pipe probe above with these local builds gave the same
observed status, GBA header, SNES WRAM and missing SNES ROM descriptor results.
The Snes9x build also printed `Map_LoROMMap` on stdout. Neither process had a
UDP endpoint at the point `lsof` checked. The original ROM files were unchanged;
no original saves were supplied. As above, the processes were terminated, the
screenshot and in-game interaction were not verified, and this is not an
end-to-end or stability test. Temporary build artifacts are not installations.

## Protocol and identity investigation — 2026-12-04

Inspection of the official RetroArch 1.22.2 source at commit
`69a4f0ea1e8aaf442ae4858f2e7f2b31a1776576` found:

- Stdin replies are written and flushed to stdout. `GET_STATUS CONTENTLESS`
  and `GET_CONFIG_PARAM` replies do not have a trailing newline in this build.
  A parser must handle these cases, extra stdout output and partial reads; a
  general line-only parser is insufficient. A timed-out or ambiguous reply must
  invalidate the channel rather than be attributed to the next request.
- `GET_STATUS` reports a system identifier and content basename, not a unique
  content or core identity. Its CRC is not a safe substitute. `LOAD_CORE` is
  available as a command, and the menu can also change running content. Polling
  names cannot prove that a same-basename swap did not happen between polls.
- The Windows source implements stdin pipe reads with `PeekNamedPipe` and
  `ReadFile`. Source presence is evidence of a possible implementation, not
  evidence that the distributed Windows executable has a working private pipe.

A further disposable macOS probe with the installed Snes9x sent a memory read
and status together and received both replies in order. `SCREENSHOT` produced a
PNG in the isolated screenshot directory and no stdout reply. Sending
`CLOSE_CONTENT` did not produce an observed contentless status in this probe;
`QUIT` did not terminate within six seconds, so the probe terminated its own
process. These results do not establish why the commands did not take effect or
whether other builds behave similarly. Save, state, system and screenshot paths
were isolated, and no original save was supplied.

### Candidate design and unresolved requirements

Use a launcher-owned private pipe per child process, if each distributed build
passes the transport gate. A single broker should serialize all commands,
including capture, and retain sole ownership of stdout; platform launchers
must restrict inherited handles and supervise the child. The broker needs
command-specific bounded framing, timeouts and a fail-closed reconnect policy.
Its evidence contract should bind the verified session file, intended core,
child process and channel to one session, and invalidate on exit, transport
failure or any observed content/core transition. Do not interpret no observed
transition as proof that none occurred.

For GBA, full comparison of exposed ROM bytes can establish a point-in-time
match, subject to consistent reads; random checks detect some swaps but do not
guarantee continued identity. For Snes9x the tested interface did not expose
ROM bytes. Under the homebrew trust model, a launcher-controlled session can
instead bind the verified session copy and selected core to its child process
and private channel, trusting normal operation rather than requiring anti-tamper
proof. Detect observable transitions, discard stale values on failures, and
require a session restart after content or core changes that cannot reliably be
observed. Evaluate console launchers under the same model; direct attach has
weaker evidence and must not be presented as a launcher-controlled session.

Private pipes limit network exposure and bind responses to a child, but do not
protect against hostile software running as the same user. The goal is normal
homebrew use, not protection against a hostile local user. Ordinary user-driven
content changes should be detected where practical and otherwise require a
restart; the interface must not claim that every swap can be detected.

The present investigation cannot establish Windows feasibility: no Windows
machine was available in this environment. Test the actual stable executable
with private inherited pipes, handle restrictions, saves and screenshots before
replacing the existing Windows loopback guard or claiming support.
