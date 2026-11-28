# Workshop and layout validation

The Workshop displays simulated data and reloads layouts and PNGs when they are
saved. It does not require a ROM or RetroArch. ROMs and saves are not stored in the project.
For a live macOS game session, use `scripts/run-game-macos.sh` with the full
path to a ROM outside the checkout; that is separate from the simulated Workshop.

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
Each game has one simulated data file in `workshop/sample-data/<system>/<profile>.json`. Edit its `values` to preview changes; optional `state` and `error` fields can simulate a different session state. The Workshop watches
layout, catalog, PNGs and sample data; invalid edits retain the last valid scene.
For example, edit `values.energy` in the Super Metroid sample file and save;
the preview updates without restarting. To preview an unavailable game, add
`"state": "WAITING"` (and optionally an `error` string); remove `state` to
return to normal simulated data. These edits never affect the running game.
Save a correction to retry, or press F5. Esc closes the window. During gameplay,
F5 reloads manually. Zoom accepts integer values from 1× to 6×.

See the [component guide](../assets/COMPONENTS.md) for layout syntax, drawing
order, native image dimensions, the 320×240 screen and scale examples. Game
catalogs in `profile/<system>/<game>/components.md` list available components.

## Start a design for a new game

```sh
python3 scripts/new-game.py my-game --system snes --title "My Game" --initials MG
./scripts/workshop.sh snes-my-game
./scripts/validate-layouts.sh profile/snes/my-game/layout.json
```

The scaffold asks for a unique two- or three-letter game abbreviation if `--initials` is omitted in an interactive terminal. For scripts, pass `--initials` explicitly. The scaffold stores this abbreviation in the game’s `profile.json`; the Command Center uses it for the game badge. The generated profile is marked `design_only` until live game support is implemented.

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
python3 scripts/test_workshop_reload.py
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

A future GitHub workflow should run the self-test and validator on changes to
assets, sample data or the validator, without ROMs or saves. It is not yet set up.
