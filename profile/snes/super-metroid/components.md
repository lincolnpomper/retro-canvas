# Super Metroid — component catalog

This file lists the components available for Super Metroid.

For layout rules, positioning, backgrounds, and image sizes, see the
[component guide](../../COMPONENTS.md).

## Components

| Component name | Source / binding |
| --- | --- |
| `game.title` | `shared/font.png`: {title} |
| `session.status` | `shared/font.png`: {state}. Diagnostic component; intended for development and testing. Omit from finished layouts if not needed. |
| `energy.label` | `shared/font.png`: ENERGY |
| `energy.value` | `shared/font.png`: {energy} / {max_energy} |
| `energy.bar` | `images/placeholder-energy-full.png`, `images/placeholder-energy-empty.png` |
| `ammo.missile.label` | `shared/font.png`: MISSILES |
| `ammo.missile.value` | `shared/font.png`: {missiles} / {max_missiles} |
| `ammo.super_missile.label` | `shared/font.png`: SUPER MISSILES |
| `ammo.super_missile.value` | `shared/font.png`: {supers} / {max_supers} |
| `ammo.power_bomb.label` | `shared/font.png`: POWER BOMBS |
| `ammo.power_bomb.value` | `shared/font.png`: {power_bombs} / {max_power_bombs} |
| `world.location` | `shared/font.png`: {area_name} |
| `time.value` | `shared/font.png`: TIME {hours:02}:{minutes:02}:{seconds:02} |
| `session.message` | `shared/font.png`: {error}. Optional diagnostic message for development and testing. |
| `session.read_only` | `shared/font.png`: READ ONLY |
| `ammo.missile.icon` | `images/placeholder-missile.png` |
| `ammo.super_missile.icon` | `images/placeholder-super-missile.png` |
| `ammo.power_bomb.icon` | `images/placeholder-power-bomb.png` |
| `energy.reserve.value` | `shared/font.png`: {reserve_energy} / {max_reserve_energy} |
| `equipment.items.value` | `shared/font.png`: ITEMS {equipped_items:hex4} |
| `equipment.beams.value` | `shared/font.png`: BEAMS {equipped_beams:hex4} |
