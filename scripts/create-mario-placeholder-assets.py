#!/usr/bin/env python3
"""Create the five basic native-size Mario PNG placeholders (Python stdlib only)."""
import struct
import zlib
from pathlib import Path

OUTPUT = Path(__file__).resolve().parents[1] / 'profile/snes/super-mario-world/images'
ITEMS = {
    'reserve-item-mushroom.png': (239, 83, 80, 255),
    'reserve-item-flower.png': (255, 159, 67, 255),
    'reserve-item-star.png': (255, 224, 102, 255),
    'reserve-item-feather.png': (99, 179, 255, 255),
}


def png(width, height, pixel):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    rows = b''.join(b'\0' + b''.join(bytes(pixel(x, y)) for x in range(width)) for y in range(height))
    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def main():
    files = {name: png(16, 16, lambda x, y, color=color: color if 0 < x < 15 and 0 < y < 15
                      else tuple(v // 2 for v in color[:3]) + (255,)) for name, color in ITEMS.items()}
    files['reserve-box.png'] = png(24, 24, lambda x, y: (93, 190, 230, 255)
                                 if min(x, y, 23-x, 23-y) < 2 else (0, 0, 0, 0))
    existing = [name for name in files if (OUTPUT / name).exists()]
    if existing:
        raise SystemExit('Refusing to overwrite existing artwork: ' + ', '.join(existing))
    OUTPUT.mkdir(parents=True, exist_ok=True)
    for name, data in files.items():
        (OUTPUT / name).write_bytes(data)
        print(OUTPUT / name)


if __name__ == '__main__':
    main()
