# Metroid Zero Mission — component catalog

This file lists the components available for Metroid Zero Mission.

For layout rules, positioning, backgrounds, and image sizes, see the
[component guide](../../../assets/COMPONENTS.md).

## Components

| Component name | Source / binding |
| --- | --- |
| `session.status` | {state}. Diagnostic component; intended for development and testing. Omit from finished layouts if not needed. |
| `energy.value` | {energy} / {max_energy} |
| `energy.bar` | `images/components/energy-bar-full.png`, `images/components/energy-bar-empty.png` |
| `ammo.missile.value` | {missiles} / {max_missiles} |
| `ammo.missile.bar` | `images/components/ammo-missile-bar-full.png`, `images/components/ammo-missile-bar-empty.png` |
| `ammo.super_missile.value` | {supers} / {max_supers} |
| `ammo.super_missile.bar` | `images/components/ammo-super-missile-bar-full.png`, `images/components/ammo-super-missile-bar-empty.png` |
| `ammo.power_bomb.value` | {power_bombs} / {max_power_bombs} |
| `ammo.power_bomb.bar` | `images/components/ammo-power-bomb-bar-full.png`, `images/components/ammo-power-bomb-bar-empty.png` |
| `world.location` | AREA {area} / ROOM {room} |
| `time.value` | TIME {hours:02}:{minutes:02}:{seconds:02} |
| `session.message` | {error}. Optional diagnostic message for development and testing. |
