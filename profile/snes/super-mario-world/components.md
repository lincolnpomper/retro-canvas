# Super Mario World — component catalog

This file lists the components available for Super Mario World.

For layout rules, positioning, backgrounds, and image sizes, see the
[component guide](../../../assets/COMPONENTS.md).

## Components

| Component name | Source / binding |
| --- | --- |
| `lives.value` | {lives} |
| `coins.value` | {coins} |
| `dragon_coins.value` | Dragon Coins collected in the current level; not a saved completion record |
| `score.value` | {score} |
| `time.value` | {time} |
| `world.level.value` | {level:hex4} |
| `reserve.box` | `images/components/reserve-box.png` |
| `reserve.item` | `images/components/reserve-item-mushroom.png`, `images/components/reserve-item-flower.png`, `images/components/reserve-item-star.png`, `images/components/reserve-item-feather.png` |
| `reserve.item.mushroom` | `images/components/reserve-item-mushroom.png`; Only shown when item_box = 1 |
| `reserve.item.flower` | `images/components/reserve-item-flower.png`; Only shown when item_box = 2 |
| `reserve.item.star` | `images/components/reserve-item-star.png`; Only shown when item_box = 3 |
| `reserve.item.feather` | `images/components/reserve-item-feather.png`; Only shown when item_box = 4 |


## Reserve Item Rules

`reserve.box` is the frame; `reserve.item` chooses the held-item PNG. Position
them independently, without including the frame in the item image. Add only
`reserve.item`: it automatically selects the PNG corresponding to the game data.
Individual variants remain supported for older layouts, but are hidden in the editor.
Session diagnostics are written to the session log instead of the canvas.

The item values are: 0 = nothing, 1 = mushroom, 2 = fire flower, 3 = star,
and 4 = cape feather. The default layout includes the frame and item. Their
intentional overlap is allowed by the layout validator. The `powerup` and
`item_box` values remain available to the Lua interpreter and renderer; they
are not listed as visual text components.

The included PNGs are placeholders: the frame is 24×24 pixels and each item is
16×16 pixels. Edit `item_box` in the Workshop sample data to preview an empty box or any item.

## Dragon Coins

`dragon_coins.value` shows the current level's counter as a number. Some levels
can contain more than five; this value is not capped at five. The original
SNES HUD hides its coin indicators after five, but the underlying counter can
continue. The component is shown only when valid gameplay data is available.
See [profile validation](../../../profile/snes/super-mario-world/validation.md)
for observed behavior and remaining limits.
