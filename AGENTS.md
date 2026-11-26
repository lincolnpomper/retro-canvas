# Screenshots

To capture both screens of the RG DS Plus over SSH, run
`./scripts/screenshot-rgdsplus.sh`. DSI-2 is the upper screen and DSI-1 is the
lower screen. To capture a running local macOS RetroArch session and a fresh
Retro Canvas panel snapshot, run `./scripts/screenshot-retroarch-and-canvas-macos.sh`
(optionally pass the session directory). The Mac panel is a newly rendered
snapshot, not a capture of the existing window. Mac PNGs use logical display
pixels rather than Retina backing pixels and preserve the game scale. Inspect and show images when
helpful; do not start or interrupt a game merely to capture it unless requested.

Both scripts save PNG pairs in `~/Documents/Retro-Canvas/screenshots`, named
`screenshot-YYYYMMDD-HHMMSS-UNIQUE-top.png` and `...-bottom.png`. Set
`RETRO_CANVAS_SCREENSHOTS_DIR` to change the destination; for the console,
`RETRO_CANVAS_SSH_HOST` changes the SSH alias.
