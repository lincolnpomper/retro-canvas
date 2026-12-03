# Super Metroid — component catalog

This file lists the components available for Super Metroid.

For layout rules, positioning, backgrounds, and image sizes, see the
[component guide](../../../assets/COMPONENTS.md).

## Components

| Component name | Source / binding |
| --- | --- |
| `energy.value` | {energy} / {max_energy} |
| `energy.bar` | `images/components/energy-full.png`, `images/components/energy-empty.png` |
| `ammo.missile.value` | {missiles} / {max_missiles} |
| `ammo.super_missile.value` | {supers} / {max_supers} |
| `ammo.power_bomb.value` | {power_bombs} / {max_power_bombs} |
| `world.location` | {area_name} |
| `time.value` | TIME {hours:02}:{minutes:02}:{seconds:02} |
| `ammo.missile.icon` | `images/components/missile.png` |
| `ammo.super_missile.icon` | `images/components/super-missile.png` |
| `ammo.power_bomb.icon` | `images/components/power-bomb.png` |
| `energy.reserve.value` | {reserve_energy} / {max_reserve_energy} |
| `equipment.items.value` | ITEMS {equipped_items:hex4} |
| `equipment.beams.value` | BEAMS {equipped_beams:hex4} |
