# Super Metroid — PNG package for designers

Edit the PNGs and `layout.json`; Workshop reloads them automatically on save.
During a live game, focus the companion and press F5 to reload. No C++
rebuild is needed. PNG alpha is supported. Use integer scale factors for pixel art.

| File | Native size | Purpose |
|---|---|---|
| `energy.png` | 8×6 | Energy HUD tile including transparent spacing |
| `energy-empty.png` | 8×6 | Same tile at 25% opacity, used as the empty track |
| `energy-bar-full.png` / `energy-bar-empty.png` | 144×6 | Complete native bar strips used by the component |
| `energy-label.png` | 32×8 | Original ENERGY label |
| `missile.png` | 24×16 | Missile icon |
| `super-missile.png` | 24×16 | Super missile icon |
| `power-bomb.png` | 24×16 | Power bomb icon |
| `hud-native.png` | 256×32 | HUD reference strip |
| `reference-native.png` | 256×224 | Original unscaled gameplay screenshot |
| `reference-scaled-original.png` | original uploaded size | Lincoln's earlier scaled sample, preserved; not used by the layout |

Only energy has a dynamic image bar. Ammunition uses PNG icons and numeric
text. The PNG bitmap font is `assets/shared/font.png`; the old C++ glyph pixel
patterns are gone. The font atlas uses 4×5 cells (3×5 glyph plus spacing), in
this order: `ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 /:,-`.

## Components and energy bar

See [components.md](components.md) for the available names. The layout has only
placement, for example:

```json
{"name": "energy.bar", "x": 8, "y": 52}
```

The bar now uses `energy-bar-full.png` / `energy-bar-empty.png`, precomposed
144×6 native strips. Their size comes from the PNGs. The original 8×6 tile is
preserved as a source asset. A single global RetroArch scale applies to the
whole panel. No width, height or per-component scale appears in the layout.

## Source and extraction

The PNGs were cropped from the local retail NTSC game running in Snes9x with
the downloaded Shadow Strider save. RetroArch used square pixels, integer 1×,
no shader/filter, and CPU framebuffer screenshots. The resulting file is
256×224, not 4:3 and not a scaled desktop screenshot.

`extraction.json` records the source SHA-256 and crop coordinates. Colored RGB
pixels are unchanged; pure black HUD background becomes transparent. The empty
tile is a derived opacity variant, not a screenshot of an empty in-game tank.
No AI redraw or downsampling was used. These game-derived PNGs are local
reference assets and are ignored for publication; placeholders must replace them
in the public package. See docs/ART_AND_EXTRACTION.md.

Reproduce extraction with Pillow available in your authoring Python environment:

```sh
python scripts/extract-super-metroid-assets.py /path/to/native-256x224.png
```

The default output is outside the project, under `~/Documents/Retro-Canvas/research/extracted-assets/super-metroid`. Set `RETRO_CANVAS_DATA_DIR` or pass `--output` to choose another location.
Pillow is only used for asset preparation; the application remains C++/SDL2.
