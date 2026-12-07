---
name: retro-canvas-screenshots
description: Capture and inspect Retro Canvas game and panel screenshots from the RG DS Plus console or a running local macOS RetroArch session. Use when asked to capture or check the console screens or a local game and Canvas panel.
---

# Retro Canvas screenshots

Run commands from the Retro Canvas repository root.

- For both RG DS Plus screens over SSH, run `./scripts/screenshot-rgdsplus.sh`.
  DSI-2 is the upper screen and DSI-1 is the lower screen.
- For a running local macOS RetroArch session and a fresh Canvas panel snapshot,
  run `./scripts/screenshot-retroarch-and-canvas-macos.sh`, optionally passing
  the session directory. The panel is newly rendered, not a capture of the
  existing window. Mac PNGs use logical display pixels and preserve game scale.

Both scripts save PNG pairs in the `screenshots` directory configured in
`~/Library/Application Support/Retro Canvas/settings.json`, defaulting to
`~/Documents/Retro-Canvas/screenshots`. Files are named
`screenshot-YYYYMMDD-HHMMSS-UNIQUE-top.png` and `...-bottom.png`.
The `console_host` setting selects the SSH alias.

Inspect and show images when helpful. Do not start or interrupt a game merely
to capture it unless requested.
