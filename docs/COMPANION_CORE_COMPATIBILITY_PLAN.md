# Companion core compatibility and identity plan

## Outcome and scope

Make live memory collection extensible across RetroArch builds, cores, games,
and future systems on macOS and Windows. Remove CRC32 as a prerequisite or
authority for identifying running content, while retaining practical game
identification, read-only memory access, session isolation, and clear failures.

The intended setting is ordinary homebrew use, not an adversarial anti-cheat or
anti-tampering system. For a session launched and controlled by Retro Canvas,
trust the launcher, RetroArch, core and local user to run the selected content.
Verify the selected ROM and session copy, bind the resulting profile to the
child process and its communication channel, and detect normal lifecycle
changes where the available interfaces allow it. Do not describe this as proof
against deliberate tampering or claim every unobservable content swap is
detected. Document that changing content or core outside the controlled session
requires restarting the session when reliable change notification is absent.
Direct attach has weaker evidence and must be identified separately.

The immediate targets are the existing mGBA/GBA and Snes9x/SNES combinations.
NES is an example of a future extension, not a deliverable of this plan. Do not
add a new game, core, or console solely to demonstrate the architecture.

Execute the investigation on a Mac with RetroArch already installed and on
Windows. Record the exact RetroArch build, core build, platform, game revision,
and observations. Do not install or update RetroArch on the Mac as part of this
plan. The work described below is not yet implemented or validated.

## Baseline and constraints

The baseline inspected for this plan is `main` at `9308393` and the fetched
`origin/feature/windows-features-upgrades` at `b4d4eda`. Recheck the latest
checkout and merge relevant later work before implementing; do not overwrite
changes made on another machine.

- `companion-core` contains the shared reader and collector. In
  `src/core/transport.cpp`, `UdpReader` currently selects the command and SNES
  address translation based on the profile system. `src/core/profiles.cpp`
  selects a profile using the `GET_STATUS` CRC, then checks core identity or
  a GBA ROM header.
- The Windows-only `VerifiedSessionReader` in `src/app/verified_session.cpp`
  compares exposed GBA ROM memory with a verified session copy when CRC is
  missing. Its random follow-up checks detect many accidental changes, not all
  changes, and it currently presents the expected CRC to the collector.
  Windows selects the session core and identity checks by system; the Mac launcher
  does not use this fallback.
- The tested Windows stable RetroArch 1.22.2 build `69a4f0e` returned the SNES
  CRC but listened on `0.0.0.0`; the launcher rejects it because it cannot
  enforce loopback. A tested newer build supported loopback but omitted CRC.
  With the tested Snes9x, `READ_CORE_RAM` returned WRAM, while a ROM read via
  `READ_CORE_MEMORY 808000` had no descriptor. This does not prove that other
  SNES regions or cores behave the same way.
- The Mac launcher enables UDP commands without setting a bind address. Its
  actual listening address has not been established by the Mac documentation.
  Sending packets to `127.0.0.1` alone does not restrict where the server
  listens. Console launch and direct-attach modes also use the shared
  collector and must not silently regress.
- RetroArch removed CRC from `GET_STATUS` in
  [upstream commit 8b91d207](https://github.com/libretro/RetroArch/commit/8b91d207a9732e5994e2b1642f841188e3b4dd5f).
  Configurable network binding was introduced in
  [commit b5172eda](https://github.com/libretro/RetroArch/commit/b5172edaa176ed76c286af67b30e68d979c185ff).
  A version number alone does not establish either capability.

Scope the CRC change to **running-game identity**. Do not remove CRC checks
used for unrelated purposes, such as ZIP or PNG integrity, or delete existing
profile metadata without checking its other consumers. The launcher can
continue using the existing SHA-1 profile match; it identifies the selected
file, not by itself the content currently running.

## 1. Establish the compatibility matrix

Before changing the architecture, reproduce the relevant combinations with
isolated sessions and disposable save copies. Do not start or interrupt an
existing game merely to capture evidence.

1. On Windows, test the official stable build already available and the
   currently used newer build. On Mac, use the existing installation and note
   its exact build. Test mGBA with a supported GBA game and Snes9x with a
   supported SNES game where the existing launcher permits it.
2. Record separately: process startup, command transport and actual listening
   address, status fields, memory read method and regions, running-content
   identity evidence, panel updates, and normal shutdown. Record a blocked
   launcher as blocked, not as evidence that the game or core passed.
3. Keep the current core-specific results distinct from general claims about a
   console. Confirm that the data read changes with an observed in-game action,
   using existing validation workflows and preserving original saves.

## 2. Investigate private stdin/stdout transport

Test this as a feasibility gate, not a guaranteed solution. The stable
RetroArch source contains stdin command handling and Windows pipe reading, but
the actual distributed executable and each platform must be verified.

1. Launch a disposable, isolated RetroArch process with
   `stdin_cmd_enable = "true"` and `network_cmd_enable = "false"`, with private
   pipes for input and output and stderr collected separately. Ensure effective
   save, state, system, and screenshot paths point to the session before launch.
2. With the game loaded, send newline-terminated `GET_STATUS`, the relevant
   read-only memory commands, and any command required by existing capture
   workflows. Check exact responses, framing, buffering, timeouts, partial
   output, and whether stdout contains non-protocol output. Include startup and
   contentless behavior; do not assume every response is newline-terminated.
3. Confirm no command UDP socket is opened; check process identity and actual
   endpoints using the operating system's tools. Confirm that the process
   remains responsive, exits cleanly, and never modifies the original save.
   Repeat on Mac without installing RetroArch.
4. If this works, use a transport abstraction with platform-specific process
   and pipe setup and shared protocol parsing where appropriate. Handle pipe
   ownership, restricted handle inheritance, child termination, broken pipes,
   bounded buffering, and logs without blocking the UI or losing responses.
   Verify concurrent requests and screenshots cannot steal each other's replies;
   preserve existing capture behavior, including the Mac capture path that
   currently invokes RetroArch's UDP `SCREENSHOT` command.
5. If it does not work, record the exact build and failure. Do not claim stable
   support or bypass a safety check. Evaluate a supported upstream mechanism or
   a maintained RetroArch change as a separate decision; do not silently expose
   UDP or require users to change firewall rules as an automatic fallback.

Keep UDP only where the actual command socket is verified to be restricted to
loopback for the correct process and session, before the panel connects. Test
both IPv4 and any applicable IPv6 endpoints. Preserve the Windows guard until
an alternative transport has passed these checks; address Mac and console
exposure explicitly rather than assuming client-side localhost is sufficient.
Loopback and private pipes do not protect against a hostile process running as
the same user; document the intended threat model.

## 3. Replace CRC-based runtime identity

Define explicit evidence and lifecycle for an identified session. The
collector should receive a profile identity and its evidence through a
typed contract, not select a profile from CRC or synthesize a CRC to represent
verification. A missing, matching, or incorrect `GET_STATUS` CRC must not
decide identity. Accept and ignore the optional field for protocol compatibility.

1. Verify the selected ROM against its profile before launch and verify the
   copied session file. Treat this as evidence about that file only. Define
   which process, core, content and session the evidence applies to, how it is
   bound to the channel, when it expires, and how changes invalidate it.
2. Evaluate a running-content identity method for each supported combination.
   A full comparison against exposed ROM memory is one candidate for GBA;
   measure its latency and retain explicit limits and failure handling. Random
   subsequent sampling is probabilistic, not proof that all bytes remain
   unchanged. Do not assume Snes9x exposes ROM bytes or that WRAM proves ROM
   identity.
3. For SNES, assess the launcher-controlled session as practical identity
   evidence without CRC, including how normal content changes are handled.
   The verified copy, process, core and private channel together support the
   stated trust model; they do not prove which content remains loaded against
   deliberate or unobservable changes. Document the limitation and require a
   session restart after changes that cannot be observed reliably.
4. Detect and invalidate identity on observed content/core changes,
   disconnects, process exits, reconnects, and uncertain transport state.
   Discard stale data and re-establish evidence before returning live values.
   Test swaps to a different ROM with the same basename and to a different core,
   including changes during a sample; record any that cannot be detected and
   explain the restart requirement rather than claiming complete detection.
5. Define direct-attach behavior explicitly: without evidence binding the
   connected process and running content to a verified profile, report
   unverified and withhold game values. Preserve a safe direct-attach path only
   where equivalent evidence can actually be obtained. Apply the same rule to
   console sessions; migrate and validate them or report the blocker rather
   than quietly falling back to CRC.

## 4. Refactor the shared core for expansion

Apply small, testable interfaces where they separate real responsibilities;
avoid a plugin framework or speculative abstractions.

- Separate command transport, RetroArch protocol/response parsing, memory
  mapping, identity verification, and profile interpretation. Keep platform
  process management in the launchers. `Reader` is an existing seam to assess,
  not a requirement to preserve its current shape or UDP-specific fast path.
- Model memory access by explicit core/system capabilities and regions. Preserve
  GBA system-address reads and the validated Snes9x SNES WRAM translation;
  reject unknown ranges and do not infer cartridge RAM, coprocessor memory, or
  another core's mapping. Adding a future adapter should not require branching
  on game names in transport or collector code.
- Move platform-neutral identity and collection logic out of Windows-only
  application wiring as appropriate. Do not change profile JSON schemas
  speculatively: if shared metadata is needed, version or migrate it, preserve
  existing workspaces, and update validation, catalog, launchers, and tests.
- Preserve sampling guards, pointer bounds, stale-data handling, script
  interpretation, and read-only access. Ensure unsupported combinations return
  explicit diagnostics rather than plausible but unverified values.

## 5. Integrate and validate

Update the Command Center, CLI, panel, captures, and relevant launchers together.
Capability reporting must distinguish missing files, untested builds, unsupported
transport or memory regions, and unverified content. Show actionable errors;
do not claim a core is supported merely because its file exists or its version
matches. Keep existing experimental gates until real end-to-end validation
justifies changing them.

Add targeted automated tests for protocol framing and malformed responses,
transport failures and shutdown, both memory adapters, identity invalidation,
CRC-present and CRC-absent responses, ROM/core swaps, missing descriptors,
partial reads, stale samples, and existing profile/workspace compatibility.
Test that the panel never emits live values when identity is unverified.
Run the relevant existing CMake/CTest suites and platform-specific launcher
tests on each machine; include console shared-core regression tests.

Perform end-to-end checks for each available platform/core combination:

1. Launch from Command Center using the exact installed RetroArch and core;
   record the selected transport and identity evidence. Check the actual
   bound address if UDP is used.
2. Observe correct live values and an in-game change, then test pause,
   transition, content/core change, disconnect, process exit, and restart.
   Verify errors and recovery, captures, and that original saves remain
   unchanged. Preserve failed-session logs without publishing ROMs or saves.
3. Validate Mac and Windows separately; do not infer platform support from
   unit tests or the other platform. Verify console and direct-attach behavior
   or explicitly report them blocked if the required environment is absent.
4. After implementation, update the relevant existing documentation and
   compatibility matrix with verified builds, limitations, and user-facing
   recovery steps. This plan alone does not update those documents.

## Completion criteria

- Supported live sessions do not rely on RetroArch's CRC field, and no
  synthetic CRC is used to imply verification.
- Each enabled platform/core/game combination has a documented, tested
  transport, memory mapping, and running-content identity method; unsupported
  combinations fail closed with a useful explanation.
- Stable Windows support is claimed only after the actual build passes an
  end-to-end test. Mac support is independently tested without installing or
  updating RetroArch. Console and direct-attach behavior are preserved safely
  or their explicit blockers are reported.
- Tests cover both existing systems and the extension seams without claiming
  support for a future system or a core that has not been validated.
