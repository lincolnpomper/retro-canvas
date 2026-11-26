# Super Mario World — component catalog

This file lists the components available for Super Mario World.

For layout rules, positioning, backgrounds, and image sizes, see the
[component guide](../../COMPONENTS.md).

## Components

| Component name | Source / binding |
| --- | --- |
| `game.title` | `shared/font.png`: {title} |
| `session.status` | `shared/font.png`: {state}. Diagnostic component; intended for development and testing. Omit from finished layouts if not needed. |
| `lives.value` | `shared/font.png`: {lives} |
| `coins.value` | `shared/font.png`: {coins} |
| `dragon_coins.label` | DRAGON COINS label |
| `dragon_coins.value` | Dragon Coins collected in the current level; not a saved completion record |
| `score.value` | `shared/font.png`: {score} |
| `time.value` | `shared/font.png`: {time} |
| `player.powerup.value` | `shared/font.png`: POWERUP {powerup} |
| `reserve.value` | `shared/font.png`: ITEM BOX {item_box} |
| `world.level.value` | `shared/font.png`: {level:hex4} |
| `session.message` | `shared/font.png`: {error}. Optional diagnostic message for development and testing. |
| `session.read_only` | `shared/font.png`: READ ONLY |
| `lives.label` | `shared/font.png`: LIVES |
| `coins.label` | `shared/font.png`: COINS |
| `score.label` | `shared/font.png`: SCORE |
| `time.label` | `shared/font.png`: TIME |
| `world.level.label` | `shared/font.png`: LEVEL |
| `reserve.box` | `images/reserve-box.png` |
| `reserve.item` | `images/reserve-item-mushroom.png`, `images/reserve-item-flower.png`, `images/reserve-item-star.png`, `images/reserve-item-feather.png` |
| `reserve.item.mushroom` | `images/reserve-item-mushroom.png`; Only shown when item_box = 1 |
| `reserve.item.flower` | `images/reserve-item-flower.png`; Only shown when item_box = 2 |
| `reserve.item.star` | `images/reserve-item-star.png`; Only shown when item_box = 3 |
| `reserve.item.feather` | `images/reserve-item-feather.png`; Only shown when item_box = 4 |


## Reserve Item Rules

`reserve.box` is the frame; `reserve.item` chooses the held-item PNG. Position
them independently, without including the frame in the item image. Use either
`reserve.item` or the individual `reserve.item.*` variants to avoid duplicates.

The item values are: 0 = nothing, 1 = mushroom, 2 = fire flower, 3 = star,
and 4 = cape feather. The default layout includes the frame and item beside
`reserve.value`. Their intentional overlap is allowed by the layout validator.

The included PNGs are placeholders: the frame is 24×24 pixels and each item is
16×16 pixels. Workshop includes scenarios for an empty box and for each item.

## Dragon Coins

`dragon_coins.value` shows the current level's counter as a number. Some levels
can contain more than five; this value is not capped at five. The original
SNES HUD hides its coin indicators after five, but the underlying counter can
continue. The component is shown only when valid gameplay data is available.
See [profile validation](../../../profile/snes/super-mario-world/validation.md)
for observed behavior and remaining limits.
