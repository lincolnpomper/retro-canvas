# Included dependencies

## nlohmann/json 3.11.3

- Source: https://github.com/nlohmann/json/tree/v3.11.3
- File: `nlohmann/json.hpp`, the original single-header distribution.
- License: MIT, preserved in `nlohmann/LICENSE.MIT` and in the header.
- Header SHA-256: `9bea4c8066ef4a1c206b2be5a36302f8926f7fdc6087af5d20b417d0cf103ea6`.
- License SHA-256: `86b998c792894ccb911a1cb7994f7a9652894e7a094c0b5e45be2f553f45cf14`.

SDL2 and Lua (5.4 or newer) are external dependencies located by CMake.
The ROCKNIX build links Lua statically; profile scripts run without Lua standard
libraries and receive only the memory values read by Retro Canvas. The native application does not
include libmgba. External memory research sources are not compiled into the
binary; see the memory-source documentation for their provenance.

## stb_image and stb_image_write (PNG)

- Source: https://github.com/nothings/stb
- The original header and license are preserved in `stb/`.
- The commit and SHA-256 hashes are recorded in `stb/source.json`.
- The image decoder is compiled with PNG support only and a limit of 4096 pixels per dimension.
- The writer is used for PNG captures.
- Used by the renderer for local assets; it does not access the network.
