# Workshop data and layouts

This directory contains simulated data and layouts for use in the Workshop.

- `sample-data/<profile>.json`: simulated game data and Workshop scenarios.
- `layouts/`: alternative layouts in development. Each layout uses its `profile`
  to select the production component catalog and PNGs from `assets/`.

Run these commands from the project root:

```sh
./scripts/workshop.sh super-mario-world
./scripts/workshop.sh super-mario-world --layout workshop/layouts/super-mario-world.json --scale 2
./scripts/validate-layouts.sh workshop/layouts/super-mario-world.json
```

The first command uses the production layout. Workshop files can be versioned
for development, but are not required when running the companion with a game.
Shared unit test scenarios are in `tests/fixtures/layout-scenarios.json`.
