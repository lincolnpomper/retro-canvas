# Contributing to Retro Canvas

Retro Canvas welcomes developers, designers, and artists. You can contribute
code, layouts, artwork, documentation, or feedback. If you have an idea or
need help getting started, open a GitHub issue to discuss it.

## Developers

1. Choose an issue or describe the change you would like to make.
2. Fork this repository on GitHub and clone your fork. Create a branch for your
   changes.
3. Follow the [macOS](command-center/README.md) or
   [Windows](command-center/windows/README.md) guide to set up and build the
   project. The [development commands](docs/DEVELOPMENT_COMMANDS.md) cover
   additional tools and platforms.
4. Run the tests relevant to your changes. For example, on macOS, after building:

   ```sh
   ./scripts/validate-layouts.sh
   ctest --test-dir build/native --output-on-failure
   ```

5. Push your branch to your fork and open a pull request to this repository,
   describing what changed and how you tested it. GitHub Actions runs the
   project's build and test workflow on pull requests.

## Designers and artists

The Workshop uses simulated game data to preview your work without starting
RetroArch. Open a game in the Command Center and start the
Workshop. On macOS, **Edit Layout** provides a visual editor; on Windows, edit
the layout files and use the Workshop to preview them.

See the [Workshop guide](docs/WORKSHOP.md) for the workflow and the
[component guide](assets/COMPONENTS.md) for layout and image requirements.
Decorative PNGs live in a game's `images/decorations/` folder; component images
live in `images/components/`.

Share your proposal in an issue or pull request. If you do not use Git or
GitHub, a maintainer can help add your contribution to the project. Let us know
how you would like to be credited and agree on the terms for using, modifying,
and redistributing your artwork before it is included.

## Before submitting

- Submit work you created or have permission to contribute, and identify any
  third-party materials and their licenses.
- Do not include ROMs, BIOS files, saves, or extracted game graphics.
- Review the project [license](LICENSE.md). Artwork and third-party components
  may have their own terms.
