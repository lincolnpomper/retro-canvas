# Component guide

This guide explains how to use the game component catalogs and build layouts.


## Start Here

Each game has a folder under `profile/<system>/<game>/` with `components.md` (fields catalog),
`components.json` (runtime bindings), `layout.json` (placement), and its PNGs.
Workshop sample data is in `workshop/`. Keep layouts in progress outside the
checkout; they use the production catalogs and PNGs; see the [Workshop guide](../docs/WORKSHOP.md).
To start a simulated-only package for a new game, use
`./build/native/retro-canvas-cli --workspace "$PWD" new-game my-game --system snes --title "My Game" --initials MG`; live data requires
a separately implemented and validated game profile.

## Naming

Use the same semantic name across games when it means the same thing.
Names are lower-case and grouped by dots. PNG filenames use lowercase words separated by hyphens.
Examples:

- `session.status` — diagnostic state: LIVE/MAP/PAUSED/WAITING/DISCONNECTED.
  Useful while developing and testing; omit it from finished layouts if you do
  not want to show diagnostic information. It is available in all builds.
- `session.message` — optional diagnostic error message for development and testing.
- `energy.value` — current/max numeric energy
- `energy.bar` — dynamic energy PNG
- `ammo.missile.icon` — missile artwork
- `ammo.missile.value` — current/max missile count
- `ammo.super_missile.*` — separate super missiles when the game has them
- `ammo.power_bomb.*` — power bombs
- `lives.value`, `coins.value`, `score.value`, `time.value`
- `dragon_coins.value` — current-level Dragon Coins
- `reserve.box` — container frame for a held/reserve item
- `reserve.item` — automatically selected reserve-item PNG
- `reserve.item.mushroom` — individual conditional variant
- `reserve.item.flower`
- `reserve.item.star`
- `reserve.item.feather`

Game-specific components are welcome; do not rename distinct concepts to force
reuse. The per-game catalog is authoritative about which names exist.

## Layout

```json
{
  "profile": "snes-super-mario-world",
  "width": 320,
  "height": 240,
  "background-color": "#090E16",
  "images": [{"image": "decoration.png", "x": 8, "y": 32}],
  "texts": [{"text": "SUPER MARIO WORLD", "x": 8, "y": 8, "color": "#64DC82"}],
  "components": [{"name": "lives.value", "x": 8, "y": 32}],
  "containers": [{
    "x": 160,
    "y": 128,
    "components": [{"name": "reserve.box"}, {"name": "reserve.item", "x": 4, "y": 4}]
  }]
}
```

Use `images` to place decorative PNGs without a catalog entry. The list may
appear at the root or inside containers. Images are always visible, even before
game data is available, and the same PNG may be used more than once. Paths are
relative to the game asset package; size comes from the PNG. Files must stay
inside the package. The example image must be supplied by the designer.

An image may use `"align": "horizontal"`, `"vertical"` or `"both"` to
center it on the canvas using its PNG dimensions, for example
`{"image": "border.png", "align": "both"}`. Do not specify `x` or `y`
on a centered axis; the other coordinate may still be set. Alignment is relative
to the canvas even inside a container; the other axis remains relative to the
container. If the leftover space is odd, the extra pixel goes on the right or
bottom. Images must fit the canvas and need no width or height property.

The layout itself is the canvas. Choose any components from the game catalog;
unused components can be omitted. A layout can contain only a background.

- Put fixed text in `texts`, at the root or inside a container. `text` is
  required; `x` and `y` default to zero, `color` defaults to `#FFFFFF`, and
  `visible` defaults to `always` (also accepts `data` and `empty`). Colors use
  `#RRGGBB` or `#RRGGBBAA`. Fixed text cannot contain binding braces.
- Dynamic text, such as a value read from the game, remains a named component
  defined in the game's catalog. Its template and color are defined there.
- Each component has a `name` and optional `x` and `y` coordinates. Omitted
  coordinates default to zero and use native layout pixels.
- The background is drawn first, then root images, components, texts, and
  containers in array order. Each container draws images, components, then
  texts. Items within each list are drawn in array order.
- Containers have optional coordinates, images, components and texts. A child's position is
  relative to its container. Containers do not draw or cause overlap conflicts;
  nested containers are not supported.
- Component names must be unique within a layout. Do not specify width, height,
  scale, file names or memory addresses in a layout component.
- An omitted component does not require its PNG. When a selected PNG is missing
  or invalid, Workshop rejects the reload and keeps the last valid layout.

## Layout best practices

- Use `background-color` and `background-image` for the canvas. Use `images`
  for smaller decorative PNGs, such as a box behind an icon or value; use named
  components for dynamic game data and icons from the game catalog; use `texts`
  for fixed labels and titles.
- Place decorative images at the same level as the components they support.
  For a group that should move together, put its `images` and `components` in
  one container. The image is drawn before the components in that container.
- Check draw order across containers: a later container can cover an earlier
  one. Images can overlap freely, but components are checked against each other.
- Create PNGs at their intended layout pixel size and allow for transparent
  padding; both count toward their bounds. Use descriptive, lowercase filenames
  with hyphens and keep them in the game asset package.
- Leave room for changing values, and check contrast and readability against the
  background. Preview the sample data in the Workshop; edit its state to try views without game data.
- Run `./scripts/validate-layouts.sh` after editing. Review allowed image
  overlaps as well as reported component conflicts and out-of-bounds items.

## Canvas And Background

For the current 4:3 device, the companion uses a fixed 320x240 logical screen
for all profiles, including SNES and GBA. Global scale enlarges the output;
this size is independent of the original game resolution.
Canvas dimensions never resize the window. A smaller canvas is centered with
black borders; width > 320 or height > 240 is an error. Odd border pixels go
on the right/bottom. Coordinates stay relative to the canvas top-left.
background-color: optional #RRGGBB / #RRGGBBAA; default black.
background-image: optional PNG path relative to this game directory.
The PNG must match the canvas width/height exactly; no stretch, tile or crop.
PNG alpha blends over the color. The background is excluded from component
overlap checks.
No panel.background component is needed. Generic image components remain useful
for icons, frames and other independently positioned artwork.

## Native Pixels And Scale

A 16x16 PNG occupies exactly 16x16 layout pixels. Padding/alpha count as part
of the PNG dimensions. No per-element resize, stretch or scale is allowed.
Bars use a complete full PNG and an equally sized empty PNG, clipped by the
value/max ratio. Their total native size also comes entirely from the PNGs.
Text uses the fixed native 4x5-cell shared PNG atlas (3x5 glyph plus spacing).
Game-specific PNGs reside in their respective game directory.
The companion applies ONE integer game scale to PNGs, text and coordinates.
At 3x, a 16x16 PNG becomes 48x48 screen pixels. Use nearest-neighbor filtering.

The following examples use a 240×160 GBA image and a 256×224 SNES image,
both displayed with square pixels and no aspect correction:

| Integer scale | GBA game | SNES game | Companion canvas | Size of one source pixel |
| --- | --- | --- | --- | --- |
| 1× | 240×160 | 256×224 | 320×240 | 1×1 pixels |
| 2× | 480×320 | 512×448 | 640×480 | 2×2 pixels |
| 3× | 720×480 | 768×672 | 960×720 | 3×3 pixels |

Game pixels and companion pixels match in size only when they use the same
integer scale and have the same physical pixel size on both screens. Stretching,
non-integer scaling, aspect correction, or screens with different pixel pitches
can change that appearance. In particular, the 256×224 SNES image above is
8:7 with square pixels, not a 4:3 aspect-corrected image. SNES games can also
use other resolutions.

The largest integer scale that fits can differ between game and companion. For
example, on a 960×720 screen, a GBA image fits at 4× (960×640), while the
320×240 companion canvas fits at most at 3×. Matching pixel sizes would require
using a common scale or another presentation strategy. Matching the scales on
the console has not yet been verified.

## Retroarch

- `./scripts/run-game-macos.sh /path/to/game.sfc --save /path/to/game.srm --game-scale 2`

The launcher configures the same square-pixel integer scale for both windows.
On the current macOS Vulkan/MoltenVK driver, framebuffer resize messages let
the companion follow later scale changes. On other drivers, the configured
startup scale is retained; use --game-scale again when launching the session.
No designer setting inside a component changes scale.

## Checking

- `./scripts/validate-layouts.sh`
- `./scripts/workshop.sh snes-super-metroid`
- `./scripts/workshop.sh snes-super-metroid --scale 2`

Workshop defaults to native 1x and accepts integer zoom 1x..6x.
Workshop automatically reloads PNGs, layout, components and workshop/sample-data
after saving. F5 forces reload. JSON/PNG errors keep the last valid design.
See [the Workshop guide](../docs/WORKSHOP.md).
