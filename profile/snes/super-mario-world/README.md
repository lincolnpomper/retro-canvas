# Super Mario World — PNG placeholders

The package includes basic colored PNGs so every named image component can be
used immediately. These are temporary design markers, not original game sprites.

| File | Native size | Appearance |
|---|---|---|
| `images/reserve-box.png` | 24×24 | Cyan frame, transparent interior |
| `images/reserve-item-mushroom.png` | 16×16 | Red |
| `images/reserve-item-flower.png` | 16×16 | Orange |
| `images/reserve-item-star.png` | 16×16 | Yellow |
| `images/reserve-item-feather.png` | 16×16 | Blue |

The default layout includes `reserve.box` at (160,128) and `reserve.item` at
(164,132). The automatic item chooses from the four PNGs; item value 0 draws
no item, leaving the frame empty. Individual `reserve.item.*` variants use the
same files and remain available as alternatives. Avoid including both automatic
and individual selection at the same time.

Replace these files with designer artwork and save to update Workshop. Native
PNG dimensions determine component size. The stock composition has a 4-pixel
inset around a 16×16 item; adjust positions if changing the PNG dimensions.

```sh
./scripts/workshop.sh snes-super-mario-world reserve-empty --scale 2
./scripts/workshop.sh snes-super-mario-world reserve-mushroom --scale 2
./scripts/workshop.sh snes-super-mario-world reserve-flower --scale 2
./scripts/workshop.sh snes-super-mario-world reserve-star --scale 2
./scripts/workshop.sh snes-super-mario-world reserve-feather --scale 2
```

Run one command at a time. `normal` has an empty box; `full` includes the feather.
The normal validator command explicitly allows and reports the intentional
`reserve.box` / `reserve.item` overlap. Other component pairs remain checked.

The source utility is `scripts/create-mario-placeholder-assets.py`. It uses only
Python's standard library and refuses to overwrite existing PNGs, protecting
later designer replacements. It is not required to run Workshop or the game.
