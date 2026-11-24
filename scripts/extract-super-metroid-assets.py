#!/usr/bin/env python3
"""Crop exact HUD pixels from a native 256x224 RetroArch PNG (Pillow authoring dependency)."""
import argparse,hashlib,json,os
from pathlib import Path
from PIL import Image
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('screenshot',type=Path)
parser.add_argument('--output',type=Path,default=Path(os.environ.get('RETRO_CANVAS_DATA_DIR', Path.home() / 'Documents/Retro-Canvas/research')) / 'extracted-assets/super-metroid')
a=parser.parse_args();im=Image.open(a.screenshot).convert('RGBA')
if im.size!=(256,224):parser.error('Expected a native 256x224 core screenshot, without resize or 4:3 correction')
a.output.mkdir(parents=True,exist_ok=True)
# Coordinates refer to the stock NTSC HUD. No resampling or interpolated pixels.
boxes={'energy.png':(8,8,16,14),'energy-label.png':(8,23,40,31),
       'missile.png':(80,6,104,22),'super-missile.png':(104,6,128,22),
       'power-bomb.png':(128,6,152,22)}
for name,box in boxes.items():
 sprite=im.crop(box)
 # The HUD uses pure black as background. Keep every colored pixel unchanged.
 sprite.putdata([(r,g,b,0 if (r,g,b)==(0,0,0) else alpha) for r,g,b,alpha in sprite.get_flattened_data()])
 sprite.save(a.output/name)
energy=Image.open(a.output/'energy.png').convert('RGBA')
energy.putdata([(r,g,b,alpha//4) for r,g,b,alpha in energy.get_flattened_data()])
energy.save(a.output/'energy-empty.png')
for source,target in [('energy.png','energy-bar-full.png'),('energy-empty.png','energy-bar-empty.png')]:
 tile=Image.open(a.output/source).convert('RGBA')
 strip=Image.new('RGBA',(144,6))
 for x in range(0,144,8):strip.paste(tile,(x,0))
 strip.save(a.output/target)

im.save(a.output/'reference-native.png')
im.crop((0,0,256,32)).save(a.output/'hud-native.png')
metadata={'source_sha256':hashlib.sha256(a.screenshot.read_bytes()).hexdigest(),
          'resolution':[256,224],'resampled':False,'crops':{k:list(v) for k,v in boxes.items()},
          'black_background':'converted to transparent; colored RGB values unchanged',
          'energy-empty.png':'derived from energy.png with alpha divided by four; not a captured empty tank'}
(a.output/'extraction.json').write_text(json.dumps(metadata,indent=2)+'\n')
print('Native PNG assets extracted to',a.output)
