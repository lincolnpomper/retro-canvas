# Command Center shared contracts

These formats describe shared contracts used by the macOS and Windows apps.
Native platform adapters own file pickers, directory notifications, process
management and the OS Trash/Recycle Bin.

## CLI messages

CLI callers normally receive human-readable output. Machine consumers explicitly request structured data; event objects are UTF-8 JSON, one object per line, with `version: 1` and an `event` name. Unknown event names and unsupported versions must not be interpreted as successful results. The exit code remains authoritative. Human-readable diagnostic output can appear alongside events; consumers must not parse the wording.

- `game mac ROM ... --events-json` and `game windows ROM ... --events-json` emit `{"version":1,"event":"session_started","path":"/absolute/session"}` once the child processes have started. The process keeps running until the session finishes. A started event is not proof of a successful session.
- `capture mac --json [--session DIR]`, `capture windows --session DIR --json` and `capture console --json` emit `{"version":1,"event":"capture_complete","top":"/absolute/top.png","bottom":"/absolute/bottom.png"}` only after both images are written. Human mode keeps its two path lines. Windows captures use the running session's existing panel and serialize the screenshot command with its RetroArch reads; they do not start a second reader.
- Structured game and capture errors emit `{"version":1,"event":"error","code":"command.failed","detail":"..."}` on standard error and return a nonzero exit code. `detail` is diagnostic text, not an identifier. The generic code intentionally does not promise a more specific classification yet.
- `console-integration --host HOST --status` writes the stable token `enabled` or `disabled` on standard output and returns exit 0. An unavailable or invalid status returns a nonzero exit code; diagnostics are not status tokens.
- `sessions list --game GAME --directory DIR --json` returns an object with `version`, `directory`, `game` and `sessions`. The absolute `--directory` is optional; without it the configured session directory is used. Each entry has `name`, absolute `path` and Boolean `has_save`. A valid session directory must have a regular `profile-id.txt` of at most 4096 bytes containing the exact game ID, with trailing whitespace allowed. `has_save` requires a regular `GAME.srm`. Discovery excludes symlinks for the directory, marker and save, and excludes all Windows reparse points in those positions. The Mac app consumes this read-only report; WinUI calls the same C++ discovery directly. Each GUI independently rechecks game ownership, directory identity and activity before invoking the platform's Trash/Recycle Bin. `sessions clean --apply` is a separate, permanent-delete command and must not be used as the GUI's Trash action.
- `validate GAME --json` and `rom identify FILE --expected GAME --json` retain their documented JSON objects and process exit codes. `list --json` retains its existing game-to-layout mapping. These existing JSON outputs predate the versioned event format.
- With `--expected GAME`, ROM identification checks only the selected indexed
  profile. A match returns exit 0 with `matched: true` and a `game` object.
  A mismatch returns exit 1 with `matched: false` and no `game` object, even
  if another profile would match. An invalid selected profile is a command
  error, not a mismatch report. Without `--expected`, the CLI searches the
  catalog to identify the ROM.
- A `validate` layout report can include `invalid_layout` entries in `issues`.
  Each entry has a `path` (for example `texts[1].visible`) and a `message`.
  These entries return exit code 2 and skip geometry checks for that layout.
  Reports for unreadable or unparseable layouts can still have a single `error`.

Localized text must never be used as a protocol identifier. Only the generic structured error code is defined for game and capture; other CLI commands must use exit codes and show diagnostics without interpreting their English wording. The documented integration status tokens are machine-readable identifiers, not localized diagnostics.

## Profiles and game capability

`catalog [--game GAME] --json` is the Command Center catalog on both platforms.
It returns `{"version":1,"games":[...]}` using `profile/index.json` for
membership. Each game has `id`, `title`, `system`, optional metadata `initials`,
a `layout` relative to `profile/`, a `sample` relative to the workspace, and
`warnings` with stable `code` and `path` fields. Workspace-relative paths with
the `missing_file` warning are also collected in `missing_files`. Missing or
invalid resources do not omit a game; an invalid indexed path is returned as `layout: null` and
file actions must not use it. `workshop_ready` and `live_assets_ready` describe
file presence, not correctness. `macos_game_test` describes the profile's
macOS capability; `windows_game_test` reflects supported systems, a valid
interpreter and a SHA-1 field. Neither is permission to launch. Layout validation and
the platform's launch prerequisites are checked separately for the selected game.
Windows live testing requires a supported system, ROM identity and an available interpreter.
The core is selected by system; launch prerequisites are checked separately.
The output of `list --json` is unchanged.

Each game retains its composite ID, `initials`, ROM SHA-1 and interpreter in `profile/<system>/<game>/profile.json`. `capabilities.macos.game_test` must explicitly be true before a Mac live test is offered or launched. For a workspace profile created before `capabilities` existed, the packaged profile may supply the capability only when ID, SHA-1 and interpreter match; the user's profile is not rewritten. Explicit false or invalid capability data is not approval. Windows applies its own catalog and runtime checks instead of inferring support from the Mac setting. Adding an interpreter alone does not establish platform validation. The Workshop can use design-only profiles without live-test support.

## Layout preview

`preview GAME [--layout FILE] [--sample-data FILE] --json` resolves one layout
for the Command Center's built-in Workshop preview. The native interface draws
this result itself; it is a close preview, not a pixel-exact Canvas render.
The separate SDL Workshop window remains the exact renderer and is the only one
offering integer window multipliers.

The command is one-shot and does not write files. `--layout` can point to an
unsaved draft (for example a temporary copy of the edited JSON); its `profile`
must match `GAME`, and assets resolve through that profile's indexed package.
Without `--sample-data`, the profile's file in `sample-data` is used. Older
workspaces without that folder continue to use `workshop/sample-data`.
Invalid layouts, sample data or missing assets return a nonzero exit code and a
`retro-canvas-cli: ...` diagnostic on standard error; callers must keep the last
good preview and show the existing `validate` report instead of parsing it.

The output is `{"version":1, ...}` with:

- `profile`, absolute `layout_file` and `sample_data_file`.
- `screen`: the fixed `{width:320, height:240}` Canvas screen.
- `canvas`: `width`, `height`, the centered origin `x`/`y` on the screen,
  `background_color` as `#RRGGBBAA`, and an absolute `background_image` or null.
- `font`: absolute `file` of `shared/font.png`, the glyph `alphabet`, and
  `cell_width`, `glyph_width`, `glyph_height` in pixels.
- `catalog`: the profile's `components.json` entries as `name`, `type` and a
  designer-facing `label`. Interfaces show the label, not the name.
- `elements`: draw order, back to front. Each has `id`, `type`, canvas-relative
  `x`/`y` (container offsets already applied), Boolean `visible` and `source`.

`source` is `{list, index, container}` and locates the entry in the layout file:
`list` is `images`, `components` or `texts`, `index` is the position within that
list, and `container` is the index in `containers` or null for the root lists.
Editors change that entry and request a new preview; they must not edit
elements by `id`.

Per type:

| `type` | Fields |
|---|---|
| `text` | `text` already formatted with sample data (empty when hidden), `color` `#RRGGBBAA`, integer `scale` |
| `image` | `width`, `height`, absolute `file`; the PNG is stretched to the box |
| `image_bar` | `width`, `height`, absolute `file` and `empty_file`, `tile_width`, `fill_width` from 0 to `width` |
| `state_image` | absolute `file` for the current value and its native `width`/`height`; `file` is null when hidden |

Drawing rules that a native preview must follow:

1. Clear the screen to black, clip to the canvas rectangle, fill
   `background_color`, then stretch `background_image` over the canvas.
2. Skip elements with `visible: false`.
3. Text: uppercase each character and find it in `alphabet`. Glyph *i* is the
   source rectangle `(i × cell_width, 0, glyph_width, glyph_height)` drawn at
   `scale`, advancing `cell_width × scale`. Unknown characters advance without
   drawing. Stop before a glyph whose left edge plus `glyph_width × scale`
   exceeds the canvas width. Tint by `color`, including alpha.
4. Image bar: from the left, draw `empty_file` stretched to
   `tile_width × height` every `tile_width` pixels until `width`, clipped to
   `width`; then draw `file` the same way, clipped to `fill_width`.
5. Draw with nearest-neighbor sampling and integer scale only.

New fields can be added within version 1. Removing or changing a field
requires a new version.

## Settings and sessions

`settings.json` is a JSON object of absolute, platform-native paths and `console_host`; see `AppSettings` and `src/cli/settings.cpp`. Fresh settings have an empty console list and an empty default console host. Existing saved console settings are preserved. `game-test-settings.json` is currently an object keyed by composite game ID, each value containing absolute `rom`, optional `save` (string or null), and integer `scale` from 1 to 6. Paths are machine-local; they are not portable project assets. Readers reject invalid files and writers preserve entries for other games. Do not silently rewrite a malformed file. The formats are currently unversioned: adding a version requires an explicit migration rather than changing this structure in place.

The `consoles` array contains objects with `name`, unique SSH `host`, and
`model` (`rg-ds` or `rg-ds-plus`). The scalar `console_host` remains the default
host for existing command-line capture workflows; the GUIs allow an explicit
console selection for deploy and capture. `console-deploy --device` records the
model in its request and defaults to `rg-ds-plus` when omitted.

The Windows app links the shared C++ settings and preference stores directly.
On macOS, `settings-file defaults HOME` returns the shared defaults,
`settings-file read FILE HOME` returns effective general settings,
and `settings-file merge FILE JSON` preserves unrecognized keys for saving.
`preferences read FILE` reads per-game preferences, and
`preferences merge FILE GAME ROM SCALE [SAVE]` changes only the ROM, save
and scale fields for the selected game. These commands return JSON without
writing the file; each app retains its native atomic write. Windows
RetroArch discovery stays in the app and runs only when neither RetroArch
path was explicitly configured.

A test session is a directory under the configured `test_sessions` root named `session-YYYYMMDD-HHMMSS-ffffff-xxxxxxxx`. `profile-id.txt` contains the game ID and `retroarch.pid` may identify a running process. A copied save may be named `<game-id>.srm`. Session folders and sources must not be followed through symbolic links for deletion. The platform adapter rechecks the selection and the active process immediately before moving to Trash. The GUI never treats a missing game ID as proof of ownership.

## Localization

`command-center/localization/en.json` is the shared English catalog. Interfaces resolve stable keys to text. Curly-braced named placeholders are for presentation only; localization strings must not be interpreted as commands, paths, or protocol fields. English is the only language currently supplied. Do not add a second language without handling locale-specific plural rules and date/number formatting. Some diagnostics from legacy commands and underlying operating systems remain in their original language.
