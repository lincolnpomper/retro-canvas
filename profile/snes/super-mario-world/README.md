# Super Mario World — PNG placeholders

The package includes basic colored PNGs so every named image component can be
used immediately. These are temporary design markers, not original game sprites.

| File | Appearance |
|---|---|
| `images/reserve-box.png` | Cyan frame, transparent interior |
| `images/reserve-item-mushroom.png` | Red |
| `images/reserve-item-flower.png` | Orange |
| `images/reserve-item-star.png` | Yellow |
| `images/reserve-item-feather.png` | Blue |

The default layout includes `reserve.box` at (160,128) and `reserve.item` at
(164,132). The automatic item chooses from the four PNGs; item value 0 draws
no item, leaving the frame empty. Individual `reserve.item.*` variants use the
same files and remain available as alternatives. Avoid including both automatic
and individual selection at the same time.

For image sizing and layout rules, see the [component
guide](../../../assets/COMPONENTS.md).

```sh
./scripts/workshop.sh snes-super-mario-world --scale 2
```

Edit `workshop/sample-data/snes/snes-super-mario-world.json` while the Workshop
is open. Set `item_box` to 0, 1, 2, 3 or 4 to preview the empty box, mushroom,
flower, star or feather. See the [Workshop guide](../../../docs/WORKSHOP.md)
for preview and validation behavior.

The native `retro-canvas-cli mario-placeholders` command creates placeholder
images without overwriting existing PNGs, protecting later designer replacements.
It is not required to run Workshop or the game.
