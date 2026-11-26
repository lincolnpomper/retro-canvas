# Designer packages — component layouts

Start with [COMPONENTS.md](COMPONENTS.md). Each game has its own `components.md`
listing stable component names, PNG filenames and bindings.

`profile/<system>/<game>/` contains production layouts, catalogs and PNGs in `images/`. Simulated data
is in `workshop/sample-data/`; keep optional layouts in progress outside the checkout.
Workshop uses production by default; `--layout FILE` selects another layout
while reusing the production catalog/PNGs selected by its profile.

The designer edits `layout.json` and PNGs. Layout component entries contain a name and optional x/y (default 0):

```json
{"name": "ammo.missile.icon", "x": 8, "y": 80}
```

Include or omit images and components freely. Root images draw before root
components, followed by containers in order; each container draws its images
before its components. Size comes from each PNG. A decorative PNG belongs in
`images`, for example `{"image": "decoration.png", "x": 16, "y": 24}`;
it is always visible. Do not add per-item size, scale or memory bindings. All four shipped layouts use native canvas coordinates. The
whole panel follows a single integer game scale, without per-image stretching.

`components.json` is the integration contract maintained with the game's
interpreter. It associates semantic names with PNGs or text/data. Names can
repeat between games with the same meaning; a game may also have unique names.
A component that uses a PNG needs the listed file before it can be placed.
Unused components do not require artwork to exist.

For Mario, `reserve.box` is the container, while `reserve.item` picks its PNG
from the current item. Individual `reserve.item.*` variants can be positioned
separately instead. Basic PNG placeholders are supplied: a 24x24 transparent
frame and four 16x16 colored items. See that game's catalog for filenames and
exact values; the designer can replace these with final artwork.

Image bars use full/empty PNGs with identical natural dimensions. Text uses the
shared native bitmap atlas; its grid stays 4×5 cells. No shape primitives are
used for visible components. Set the background through `background-color`
and/or `background-image`; the image's alpha blends over the color.
The PNG must match the canvas dimensions exactly. This replaces the old
`panel.background` component; ordinary `image` components remain available for
positioned icons, frames and decorations. Background layers are not checked as
component collisions.

```sh
./scripts/validate-layouts.sh
./scripts/workshop.sh snes-super-metroid low-energy
./scripts/test-game-macos.sh /path/to/game.sfc --save /path/to/game.srm --game-scale 2
```

Workshop automatically reloads layouts, component definitions, PNGs and the
selected scenario in `workshop/sample-data/<system>/<profile>.json` after saving. Invalid edits keep the last
valid scene, with an error in the title and terminal. F5 forces another reload.
Workshop scenarios are simulated and need no ROM/emulator. See
[the Workshop guide](../docs/WORKSHOP.md). Positioning-only JSON Schema: `../profile/component-layout.schema.json`.

See [geometry validation and future CI](../docs/WORKSHOP.md) and
[layouts, scale and limits](COMPONENTS.md).

## Workshop scale

The default is **1x**, the PNGs' native size. Choose integer zoom from 1x to 6x:

```sh
./scripts/workshop.sh snes-super-metroid low-energy --scale 1
./scripts/workshop.sh snes-super-metroid low-energy --scale 2
./scripts/workshop.sh snes-super-metroid low-energy --scale 6
```

A third positional value also works: `./scripts/workshop.sh snes-super-metroid normal 3`.
The window title shows the scale. Zoom changes the whole workshop, not PNG files
or layout coordinates. The fixed logical device screen is 320x240 (4:3):
1x is 320x240, 2x is 640x480, 6x is 1920x1440. All shipped canvases fill it.
A smaller canvas is centered with black borders; one exceeding 320x240 is an
error. Canvas edits never change the window size. See [layouts](COMPONENTS.md).
