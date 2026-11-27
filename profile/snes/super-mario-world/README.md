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

Replace these files with designer artwork and save to update Workshop. Native
PNG dimensions determine component size; adjust positions to suit your artwork.

```sh
./scripts/workshop.sh snes-super-mario-world --scale 2
```

Edit `workshop/sample-data/snes/snes-super-mario-world.json` while the Workshop
is open. Set `item_box` to 0, 1, 2, 3 or 4 to preview the empty box, mushroom,
flower, star or feather. Saving the file updates the preview automatically.
The normal validator command explicitly allows and reports the intentional
`reserve.box` / `reserve.item` overlap. Other component pairs remain checked.

The source utility is `scripts/create-mario-placeholder-assets.py`. It uses only
Python's standard library and refuses to overwrite existing PNGs, protecting
later designer replacements. It is not required to run Workshop or the game.
