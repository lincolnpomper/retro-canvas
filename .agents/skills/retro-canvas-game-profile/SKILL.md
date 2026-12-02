---
name: retro-canvas-game-profile
description: Research, implement, and validate memory-backed support for a new game in Retro Canvas. Use when adding a game profile, investigating game RAM, or preparing a game component catalog for its designer; do not use for layout-only artwork edits.
---

# Retro Canvas game profiles

Work in the active Retro Canvas checkout; confirm the location and current code
before editing. Local review copies may be stale.
Project documentation, generated content, comments, and command examples are in
English. Preserve existing work and session instructions, including any request
not to commit or publish.

## Research and design

- Inspect `profile/`, `src/core/`, `src/layout/`, `assets/COMPONENTS.md`,
  `docs/MEMORY_SOURCES.md`, and `docs/WORKSHOP.md` for the current contracts.
  Read the matching `validation.md` next to a profile when present.
  A profile JSON alone does not make an arbitrary game supported: live profiles
  require a validated Lua interpreter and sampling guards.
- Prefer primary memory maps, disassemblies, symbols, and upstream core/protocol
  documentation. Record source URL, exact revision and relevant paths; review
  source licensing before incorporating material. Different games use different
  formats, so do not assume one upstream repository or parser covers all games.
- Before researching memory, check for a private location note at
  `~/.codex/retro-canvas-references.md` for local research and test-data paths;
  inspect relevant local references and
  their manifest when present. Use the sources appropriate to the target game and
  revision throughout research; local copies do not replace fresh investigation
  or gameplay validation. If suitable references are missing, find and download
  available upstream material into a local directory outside the public checkout,
  recording source URLs and revisions. Ask the user for a location or files only
  when the required material cannot be obtained or located independently. If the
  private note is absent, continue with available sources and document any gap.
  Do not assume a local manifest exists or publish downloaded third-party files.
- Identify the target ROM region and revision with a hash. Current scope favors
  SNES NTSC/USA and GBA USA; a region alone does not identify a revision. Treat
  addresses, offsets, symbols, data types, byte order, units, pointers, flags,
  game states and memory domains as separate questions. A documented candidate
  is not a gameplay-validated value.
- Verify that the selected RetroArch core and network command expose each memory
  region and translate addresses correctly. Existing Snes9x WRAM assumptions do
  not automatically cover cartridge RAM, coprocessors, or other cores. Prototype
  read-only access; never assume an unverified region or silently reinterpret it.

## Build and verify

- Use `./build/native/retro-canvas-cli --workspace "$PWD" new-game GAME_ID --system SYSTEM --title "Game Title" --initials ABC` when a new simulated
  design scaffold is useful. It does not discover memory, identify a ROM, or
  implement live support. Avoid creating a second scaffold if the game exists.
- Make the requested game work end to end within the available evidence: profile
  identity, memory reads, game-specific decoding and state guards, named
  components, initial layout, simulated Workshop sample data, and documentation.
  Keep the designer catalog useful without exposing memory addresses as layout
  requirements. Keep layouts in progress outside the checkout; version only the
  default game layout and shared sample data. Reuse names for equivalent concepts; retain distinct names for
  game-specific mechanics. Make unvalidated or simulated fields clear.
- Test a small set of important, useful memory addresses in the running game,
  prioritizing fields a player or designer can use (for example health, lives,
  collectibles, or a state guard). For each, capture the address and raw values
  before and after a deliberate in-game change, compare them with what the game
  displays, and verify its size, decoding and memory domain. Record observations
  and distinguish verified fields from documented candidates. If a read or
  launcher fails, investigate and retry practical alternatives before treating it
  as blocked; report the attempts and concrete blocker rather than claiming a
  test or live support. Do not substitute simulated data for this test.
- Check menus, gameplay, transitions, pause, disconnect, stale data, and relevant
  saves where feasible. Keep memory access read-only; preserve the user's ROM and
  original saves. Use the isolated test launcher and a disposable copy of any
  save. Test sessions are preserved by default; use temporary evidence or discard
  successful sessions when appropriate, report useful results in the console,
  and update the concise
  `validation.md` next to the JSON profile with the current verified
  facts and outstanding limitations. Keep it useful for future iterations; omit
  dates, chronological session narratives, transient test notes and routine
  platform or emulator details; retain environment details only when they affect
  compatibility or explain a validation limitation.
- Avoid macOS app/window automation for RetroArch testing: calling Computer Use
  (including `cua.getApp`) may trigger Accessibility or Screen Recording prompts
  and leave the user waiting to grant access. Use RetroArch logs, its network
  control interface, and the isolated emulator's framebuffer captures instead.
  Do not request those macOS permissions merely to observe the game. For a
  running local RetroArch session, use
  `./scripts/screenshot-retroarch-and-canvas-macos.sh SESSION_DIR` (or omit the
  argument for the latest session); it captures both the rendered game and the
  panel. Confirm the PNG files were written before inspecting them. Screenshots
  remain outside the project and public package.
  For repeatable inputs use the project's replay tooling where practical. If
  capture is unavailable, investigate the session and report the blocker rather
  than requesting screen access or claiming visual verification.
- Before launching an isolated emulator, check that save, state, screenshot and
  system paths in its effective configuration all point to that new session;
  do not copy an old configuration with stale paths. Verify the log after launch
  and stop immediately if it references another session or an original save.
- Run targeted tests and layout validation, then exercise the Workshop and real
  emulator or device when available. Report concrete observations, ROM revision,
  core, known limits and what was not tested. If the ROM, save, device, or memory
  domain is unavailable, complete independent work and state the limitation;
  do not claim live support is verified.
- Public project assets must be authorized original art or placeholders. Do not
  add ROMs, saves, extracted commercial game graphics or third-party source files
  to the public tree. Local references belong outside the publishable package;
  record attribution and licenses for material used.
