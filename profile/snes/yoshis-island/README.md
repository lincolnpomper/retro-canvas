# Yoshi's Island — designer scaffold

This package provides a starting layout with simulated counters for stars, red
coins, and flowers. It includes no game graphics. The values are not connected
to game memory; live support remains research only. See the
[component catalog](components.md) and [validation status](validation.md).

Preview the layout from the project root:

```sh
./scripts/workshop.sh snes-yoshis-island --scale 2
```

The Workshop reloads the layout and simulated data on save. Edit
`workshop/sample-data/snes/snes-yoshis-island.json` to try different counter
values; no ROM is needed. Add your own PNGs and arrange the components to create
a design. For separate drafts and image placement, see the
[Workshop guide](../../../docs/WORKSHOP.md) and
[component guide](../../../assets/COMPONENTS.md).
