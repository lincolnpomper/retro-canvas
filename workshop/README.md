# Workshop data and layouts

This directory contains simulated data and layouts for use in the Workshop.

- `sample-data/<system>/<profile>.json`: one editable set of simulated game data per profile.
Draft layouts belong in a `layouts-in-progress/` directory outside the checkout.
Each draft uses its `profile` to select the default component catalog and PNGs
from `profile/`. The Workshop does not create or manage this directory.

Run these commands from the project root:

```sh
./scripts/workshop.sh snes-super-mario-world
./scripts/workshop.sh snes-super-mario-world --layout /path/to/layouts-in-progress/snes/super-mario-world.json --scale 2
./scripts/validate-layouts.sh /path/to/layouts-in-progress/snes/super-mario-world.json
```

The first command uses the production layout. Sample data is versioned for development and is not required when running the
companion with a game. Drafts are local and are not committed.
Shared unit test scenarios are in `tests/fixtures/layout-scenarios.json`.
