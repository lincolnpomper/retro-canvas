# Workshop and layout validation

For proposed shared C++ editing behavior and future visual tools, see the
[Workshop editor roadmap](WORKSHOP-EDITOR-ROADMAP.md).

The Workshop previews layouts with simulated data. It does not require a ROM
or RetroArch. Open it from the [Command Center](../command-center/README.md)
for the selected game, or run these examples from the repository root:

```sh
./scripts/workshop.sh snes-super-metroid --scale 2
./scripts/workshop.sh snes-super-mario-world --layout /path/to/layouts-in-progress/snes/super-mario-world.json --scale 2
./scripts/workshop.sh snes-super-mario-world --sample-data /path/to/data.json
```

The default layout in `profile/` is the current classic theme. Keep draft layouts
in a `layouts-in-progress/` directory outside the checkout, and select one with
`--layout FILE`. An alternate layout uses its
`profile` to find the production catalog and PNGs when it has no local catalog.
Background images can be beside the alternate layout or in the game package.
Each game has one simulated data file in `sample-data/<system>/<profile>.json` in an installed workspace (or `workshop/sample-data/<system>/<profile>.json` in an older workspace or development checkout). Edit its `values` to preview changes; optional `state` and `error` fields can simulate a different session state. The Workshop watches
layout, catalog, PNGs and sample data; invalid edits retain the last valid scene.
For example, edit `values.energy` in the Super Metroid sample file and save;
the preview updates without restarting. To preview an unavailable game, add
`"state": "WAITING"` (and optionally an `error` string); remove `state` to
return to normal simulated data. These edits never affect the running game.
Save a correction to retry, or press F5. Esc closes the window. During gameplay,
F5 reloads manually. Workshop zoom defaults to 1× and accepts integer values
from 1× to 6×. Zoom changes the entire preview, not layout coordinates or PNG
dimensions.

## Edit a layout in the Command Center (macOS)

**Edit Layout** on the selected game opens an inline editor instead of a
window. The **In this layout** panel has three tabs:

- **Components** shows game data. Existing component keys are displayed as compact
  camelCase names (for example `unit.hp.value` becomes `unitHpValue`); the actual
  component key in the layout is unchanged.
  Each component can be added only once per layout, including entries inside
  groups. Already-used components are disabled in the add picker; removing one
  makes it available again. This restriction does not apply to fixed texts or images.
- **Texts** shows fixed text that you type. `{` and `}` are not allowed.
- **Images** shows a fixed PNG. Choose an existing file by its filename, including
  `.png`, then click Add. There are no thumbnails or paths in the selector.
  Place your artwork directly in the game's `images/decorations/` folder;
  component artwork lives separately in `images/components/`.
  The list refreshes when entering the Images tab; use Refresh after copying new
  files while that tab is open. An empty list explains where to put your PNGs.
  Only regular `.png` files in that folder are offered, not subfolders or links
  outside it. Images can be reused. The inspector also uses a file selector.
  JSON still stores the full package-relative path, such as
  `images/decorations/frame.png`. Older layouts with other image paths still load
  and keep their current value until a replacement is selected.

Drag a row to reorder entries in its tab. The order is saved in the layout's JSON
arrays when you save the layout, and is restored when you reopen it. Entries can
be reordered within their original root or group, without moving them between
groups or changing their coordinates. Array order can affect which overlapping
items are drawn on top.

Text and decorative image entries can have an optional `name`, such as
`textDefenseBase` or `imageBorder`. Lists and the inspector heading show this
stable name rather than the text content or image path; select the item to edit
its content in the inspector. Names start with a lowercase ASCII letter, contain
only ASCII letters and digits, and have at most 48 characters. They are editor
metadata and do not change rendering, runtime IDs or source locators.
Existing layouts without names still work and display `text1`, `image1`, etc.
New items receive an available numbered name, saved to JSON. Bundled layouts
have descriptive names; changing a text's content does not change its name.
The bundled assets and their references use the new folder organization.
Existing personal workspaces are not moved automatically: back up custom layouts
and artwork before accepting a managed workspace update. In a manually maintained
workspace, move assets and update their JSON references together, or keep the old
component paths and create `images/decorations/` for new decorative art.
The game's title remains above the Workshop card rather than being repeated
inside its editing header. Automatic integer zoom and Game tools remain available.
The Command Center opens without automatically selecting a game, showing its
title and a short selection hint in the empty detail area instead of a persistent
window title. The selected game's name and small system label share a fixed
header above the scrollable content. While editing, that same row contains
Run with Sample Data, Save and Close, and the introductory help text is hidden.
The actions remain visible even when viewing Game tools.
The inspector keeps X/Y in separate rows, leaving room below for future controls.
The item list has a fixed 230-point width and tabs without item counts, leaving
more horizontal space for the canvas preview as the window grows.

Select an item to edit it in the inspector. X and Y are pixels on the 320×240 screen; use the
arrows or the ↑/↓ keys. An axis centered by an image's `align` is fixed.
The item list shows names only; coordinates are displayed in the inspector.
Items inside a group use coordinates relative to that group. New items
start at 0, 0 at the top level.

The preview is a native rendering that matches the game panel closely, with simulated data;
the selected item is outlined. **Run with Sample Data** starts the real Canvas renderer
with integer zoom. **Save** (⌘S) writes `layout.json` once the preview shows your latest change.
It refuses to overwrite a file changed on disk since the editor opened. Validation issues for
the saved layout appear above the editor. Closing with unsaved edits asks for confirmation.
Saving rewrites the file with two-space indentation; key order and number spelling are preserved.

See the [component guide](../assets/COMPONENTS.md) for layout syntax, drawing
order, native image dimensions, the 320×240 screen and scale examples. Game
catalogs in `profile/<system>/<game>/components.md` list available components.

## Start a design for a new game

```sh
./build/native/retro-canvas-cli --workspace "$PWD" new-game my-game --system snes --title "My Game" --initials MG
./scripts/workshop.sh snes-my-game
./scripts/validate-layouts.sh profile/snes/my-game/layout.json
```

Pass a unique two- or three-letter game abbreviation with `--initials`. The scaffold stores this abbreviation in the game’s `profile.json`; the Command Center uses it for the game badge. The generated profile is marked `design_only` until live game support is implemented.

The command creates a game asset directory, a layout with a fixed title in `texts`,
and simulated Workshop data, then registers the default layout in `profile/index.json`.
The current scaffold creates the default layout; it does not create or manage drafts.
It refuses to overwrite an existing game or sample file. The `placeholder` value
only lets the Workshop start; it is not a verified game field. No ROM identity,
memory profile, emulator integration or live game support is generated. A
developer must research and validate those before adding real components.

## Validate layouts

```sh
./scripts/validate-layouts.sh
./scripts/validate-layouts.sh /path/to/layouts-in-progress/snes/super-mario-world.json
./scripts/validate-layouts.sh --self-test
./scripts/validate-layouts.sh --json > layout-validation.json
ctest --test-dir build/native -R workshop-reload-tests --output-on-failure
```

The Python standard-library validator checks JSON, PNGs, positions, bounds and
overlapping bounding boxes. Transparent padding counts; touching edges do not
overlap. Container offsets apply to children, but containers and backgrounds do
not collide. Mutually exclusive states do not conflict. Text bounds use the font,
sample data and conservative field limits; image bounds use exact PNG sizes.
Missing PNGs for unused components are allowed; missing selected PNGs are errors.
Entries in `images` receive generated identifiers such as `__image_0` in
validation output. Overlaps involving decorative images are allowed and reported;
component-to-component overlaps remain errors unless explicitly allowed.

The wrapper allows the intentional Mario `reserve.box`/`reserve.item` overlap.
For another intentional overlap, use `--allow-overlap name1,name2` and review it.
Exit codes: 0 pass, 1 bounds/overlap failure, 2 invalid input. The JSON output
includes positions and intersections.

The native `retro-canvas-cli validate --json` also lists independent layout
structure errors with field paths. Fix those before geometry checks run.
Unreadable files, malformed JSON, and resource failures that prevent validation
can still produce a single error.

`retro-canvas-cli preview GAME --json` resolves a layout with its sample data
into positioned elements, absolute PNG paths and a component catalog for
native Command Center previews. Use `--layout FILE` for an unsaved draft and
`--sample-data FILE` to override sample data. The format is described in
`command-center/shared/CONTRACTS.md`.

A future GitHub workflow should run the self-test and validator on changes to
assets, sample data or the validator, without ROMs or saves. It is not yet set up.
