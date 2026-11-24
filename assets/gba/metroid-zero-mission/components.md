# Metroid Zero Mission — component catalog

This file lists the components available for Metroid Zero Mission.

For layout rules, positioning, backgrounds, and image sizes, see the
[component guide](../../COMPONENTS.md).

## Components

| Component name | Source / binding |
| --- | --- |
| `game.title` | `shared/font.png`: {title} |
| `session.status` | `shared/font.png`: {state}. Diagnostic component; intended for development and testing. Omit from finished layouts if not needed. |
| `energy.label` | `shared/font.png`: ENERGY |
| `energy.value` | `shared/font.png`: {energy} / {max_energy} |
| `energy.bar` | `energy-bar-full.png`, `energy-bar-empty.png` |
| `ammo.missile.label` | `shared/font.png`: MISSILES |
| `ammo.missile.value` | `shared/font.png`: {missiles} / {max_missiles} |
| `ammo.missile.bar` | `ammo-missile-bar-full.png`, `ammo-missile-bar-empty.png` |
| `ammo.super_missile.label` | `shared/font.png`: SUPER MISSILES |
| `ammo.super_missile.value` | `shared/font.png`: {supers} / {max_supers} |
| `ammo.super_missile.bar` | `ammo-super-missile-bar-full.png`, `ammo-super-missile-bar-empty.png` |
| `ammo.power_bomb.label` | `shared/font.png`: POWER BOMBS |
| `ammo.power_bomb.value` | `shared/font.png`: {power_bombs} / {max_power_bombs} |
| `ammo.power_bomb.bar` | `ammo-power-bomb-bar-full.png`, `ammo-power-bomb-bar-empty.png` |
| `world.location` | `shared/font.png`: AREA {area} / ROOM {room} |
| `time.value` | `shared/font.png`: TIME {hours:02}:{minutes:02}:{seconds:02} |
| `session.message` | `shared/font.png`: {error}. Optional diagnostic message for development and testing. |
| `session.read_only` | `shared/font.png`: READ ONLY |
