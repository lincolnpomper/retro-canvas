# Super Mario World — PNG placeholders

The package includes basic colored PNGs so every named image component can be
used immediately. These are temporary design markers, not original game sprites.

| File | Appearance |
|---|---|
| `images/components/reserve-box.png` | Cyan frame, transparent interior |
| `images/components/reserve-item-mushroom.png` | Red |
| `images/components/reserve-item-flower.png` | Orange |
| `images/components/reserve-item-star.png` | Yellow |
| `images/components/reserve-item-feather.png` | Blue |

The default layout includes `reserve.box` at (160,128) and `reserve.item` at
(164,132). The automatic item chooses from the four PNGs; item value 0 draws
no item, leaving the frame empty. Add only `reserve.item` to the layout; the
artist can replace the PNGs above with artwork at the same paths. Legacy layouts
using individual `reserve.item.*` variants still work, but these variants are
hidden from the editor's component picker. Session diagnostics go to the log;
older Mario layouts containing `session.status` or `session.message` must remove
those entries.

For image sizing and layout rules, see the [component
guide](../../../assets/COMPONENTS.md).

```sh
./scripts/workshop.sh snes-super-mario-world --scale 2
```

Edit `sample-data/snes/snes-super-mario-world.json` in an installed workspace
(or `workshop/sample-data/snes/snes-super-mario-world.json` in a checkout) while the Workshop
is open. Set `item_box` to 0, 1, 2, 3 or 4 to preview the empty box, mushroom,
flower, star or feather. See the [Workshop guide](../../../docs/WORKSHOP.md)
for preview and validation behavior.

The native `retro-canvas-cli mario-placeholders` command creates placeholder
images without overwriting existing PNGs, protecting later designer replacements.
It is not required to run Workshop or the game.
