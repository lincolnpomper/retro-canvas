# Metroid: Zero Mission — designer package

This package contains a starting layout, a catalog of components, and PNGs for
energy and ammunition bars. The layout also includes text for values, location,
and time. See the [component catalog](components.md) for the available elements.

| Files in `images/` | Purpose |
|---|---|
| `energy-bar-full.png`, `energy-bar-empty.png` | Energy bar |
| `ammo-missile-bar-full.png`, `ammo-missile-bar-empty.png` | Missile bar |
| `ammo-super-missile-bar-full.png`, `ammo-super-missile-bar-empty.png` | Super missile bar |
| `ammo-power-bomb-bar-full.png`, `ammo-power-bomb-bar-empty.png` | Power bomb bar |

The full and empty PNGs for each bar must have matching dimensions. PNG
dimensions determine the size of the component; adjust the layout to suit your
artwork. Other PNGs in the folder are not used by the current component catalog.

Preview the default layout from the project root:

```sh
./scripts/workshop.sh gba-metroid-zero-mission --scale 2
```

The Workshop reloads changes to the layout, PNGs, and simulated data on save.
Edit `workshop/sample-data/gba/gba-metroid-zero-mission.json` to try different
values; no ROM is needed. For a separate draft, see the
[Workshop guide](../../../docs/WORKSHOP.md). Live gameplay validation is still
pending; see [validation status](validation.md) and the
[component guide](../../../assets/COMPONENTS.md).
