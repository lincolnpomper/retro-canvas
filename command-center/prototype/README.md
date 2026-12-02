# Command Center interface prototype

These standalone HTML/CSS/JavaScript mockups are design references, not the
native application:

- `current-command-center.html` preserves the current-interface mockup.
- `proposal-workshop.html` contains the proposed embedded Workshop. Select Metroid Fusion and open Workshop to try the Components,
  Texts, and Images tabs, add/remove actions, and X/Y controls. Image names
  omit `.png` and are relative to the Metroid Fusion package. The mockup tries
  to load those files from the checkout and shows a placeholder when missing.

The proposed Canvas is an interactive illustration, **not the native
renderer**. The component catalog, layout, and data are simulated. Edits exist
only in memory and never modify `layout.json` or any project file. Other games
show a message directing the user to the Metroid Fusion example. The example
validation warning does not report the selected game's actual layout. Other
buttons simulate actions and never execute commands.

On macOS, double-click either file in Finder, or run:

```sh
open command-center/prototype/proposal-workshop.html
open command-center/prototype/current-command-center.html
```

They open locally in your browser and do not need a server, network access,
installation, or build step. Changes here do not automatically change the
native app. The application code lives in `../macos/`.
