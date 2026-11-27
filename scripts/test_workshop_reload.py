#!/usr/bin/env python3
"""End-to-end Workshop editing smoke test, without touching real assets or needing a display."""
import json
import os
import shutil
import struct
import subprocess
import tempfile
import time
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    with tempfile.TemporaryDirectory(prefix='companion-workshop-') as temp:
        root = Path(temp)
        assets = root / 'assets'
        package = assets / 'test'
        package.mkdir(parents=True)
        (assets / 'shared').mkdir()
        shutil.copy2(ROOT / 'profile/shared/font.png', assets / 'shared/font.png')
        shutil.copy2(ROOT / 'tests/fixtures/green.png', package / 'tile.png')
        def write(path, value):
            path.write_text(json.dumps(value))
        def atomic(path, data):
            pending = path.with_suffix('.saving')
            pending.write_bytes(data)
            pending.replace(path)
        write(assets / 'index.json', dict(version=1, default='test/layout.json', profiles={'test': 'test/layout.json'}))
        definitions = dict(version=1, profile='test', components={
            'icon': dict(type='image', file='tile.png', visible='data'),
            'counter': dict(type='text', text='{energy}', color='#FFFFFF', visible='data')})
        write(package / 'components.json', definitions)
        layout = dict(profile='test', width=64, height=64, components=[
            dict(name='icon', x=4, y=4), dict(name='counter', x=24, y=20)])
        write(package / 'layout.json', layout)
        sample = dict(version=1, profile='test', title='Test', values=dict(energy=1))
        write(root / 'sample-data.json', sample)
        record = root / 'events.jsonl'
        captures = root / 'captures'
        env = {**os.environ, 'SDL_VIDEODRIVER': 'dummy', 'SDL_RENDER_DRIVER': 'software'}
        with (root / 'stderr.log').open('w+') as errors:
            process = subprocess.Popen([str(ROOT / 'build/native/retro-canvas'), '--workshop', 'test',
                '--assets-dir', str(assets), '--seconds', '20', '--record', str(record),
                '--capture-dir', str(captures), '--sample-data', str(root/'sample-data.json')], env=env, stdout=subprocess.DEVNULL, stderr=errors)
            try:
                def events():
                    if not record.exists():
                        return []
                    return [json.loads(line) for line in record.read_text().splitlines() if line.strip()]
                def wait(predicate):
                    end = time.monotonic() + 4
                    while time.monotonic() < end:
                        if process.poll() is not None:
                            errors.seek(0)
                            raise AssertionError(errors.read())
                        result = next((e for e in events() if predicate(e)), None)
                        if result:
                            return result
                        time.sleep(.02)
                    errors.seek(0)
                    raise AssertionError('Workshop did not update: ' + errors.read())
                def revision(number):
                    e = wait(lambda e: e['workshop_revision'] == number and e['event'] != 'reload_rejected')
                    image = captures / f'workshop-{number}.png'
                    end = time.monotonic() + 2
                    while time.monotonic() < end:
                        if image.exists():
                            data = image.read_bytes()
                            if data.startswith(b'\x89PNG\r\n\x1a\n') and data.endswith(b'IEND\xaeB`\x82'):
                                return e, image
                        time.sleep(.02)
                    raise AssertionError('Missing rendered PNG capture')
                def pixel(path, x, y, canvas_width=64, canvas_height=64, centered=True):
                    data = path.read_bytes()
                    width, height, depth, color = struct.unpack_from('>IIBB', data, 16)
                    assert (width, height, depth, color) == (320, 240, 8, 6)
                    if centered:
                        x += (320-canvas_width)//2
                        y += (240-canvas_height)//2
                    offset = 8
                    compressed = bytearray()
                    while offset < len(data):
                        length = struct.unpack_from('>I', data, offset)[0]
                        kind = data[offset+4:offset+8]
                        if kind == b'IDAT': compressed.extend(data[offset+8:offset+8+length])
                        offset += 12 + length
                        if kind == b'IEND': break
                    raw = zlib.decompress(compressed)
                    stride = width*4
                    previous = bytearray(stride)
                    for row in range(y+1):
                        base = row*(stride+1)
                        filter_type = raw[base]
                        current = bytearray(raw[base+1:base+1+stride])
                        for i in range(stride):
                            left = current[i-4] if i >= 4 else 0
                            up = previous[i]
                            upper_left = previous[i-4] if i >= 4 else 0
                            if filter_type == 1: predictor = left
                            elif filter_type == 2: predictor = up
                            elif filter_type == 3: predictor = (left+up)//2
                            elif filter_type == 4:
                                p = left+up-upper_left
                                distances = (abs(p-left), abs(p-up), abs(p-upper_left))
                                predictor = (left,up,upper_left)[distances.index(min(distances))]
                            elif filter_type == 0: predictor = 0
                            else: raise AssertionError('Unsupported PNG filter')
                            current[i] = (current[i]+predictor) & 255
                        previous = current
                    return tuple(previous[x*4:x*4+3])
                _, image = revision(1)
                assert pixel(image, 5, 5) == (0, 255, 0)
                sample['values']['energy'] = 2
                atomic(root / 'sample-data.json', json.dumps(sample).encode())
                e, _ = revision(2)
                assert e['values']['energy'] == 2
                layout['components'][0]['x'] = 12
                atomic(package / 'layout.json', json.dumps(layout).encode())
                _, image = revision(3)
                assert pixel(image, 5, 5) == (0, 0, 0) and pixel(image, 13, 5) == (0, 255, 0)
                atomic(package / 'tile.png', (ROOT / 'tests/fixtures/blue.png').read_bytes())
                _, image = revision(4)
                assert pixel(image, 13, 5) == (0, 0, 255)
                definitions['components']['counter']['text'] = 'HP {energy}'
                write(package / 'components.json', definitions)
                revision(5)
                (package / 'layout.json').write_text('{ incomplete')
                e = wait(lambda e: e['event'] == 'reload_rejected' and e['workshop_revision'] == 5)
                assert e['values']['energy'] == 2
                sample['values']['energy'] = 3
                write(root / 'sample-data.json', sample)
                time.sleep(.4)
                # The invalid layout prevents publishing even otherwise valid new data.
                assert not any(e['workshop_revision'] > 5 for e in events())
                atomic(package / 'layout.json', json.dumps(layout).encode())
                e, _ = revision(6)
                assert e['values']['energy'] == 3
                (package / 'tile.png').unlink()
                wait(lambda e: e['event'] == 'reload_rejected' and e['workshop_revision'] == 6)
                atomic(package / 'tile.png', (ROOT / 'tests/fixtures/green.png').read_bytes())
                _, image = revision(7)
                assert pixel(image, 13, 5) == (0, 255, 0)
                (package / 'tile.png').write_bytes(b'broken PNG')
                wait(lambda e: e['event'] == 'reload_rejected' and e['workshop_revision'] == 7)
                atomic(package / 'tile.png', (ROOT / 'tests/fixtures/blue.png').read_bytes())
                _, image = revision(8)
                assert pixel(image, 13, 5) == (0, 0, 255)
                # An RGBA background blends over the color, independently of icons.
                def chunk(kind, data):
                    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind+data) & 0xffffffff)
                row = b'\0' + bytes((0, 0, 0, 0))*32 + bytes((255, 0, 0, 128))*32
                rgba = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB',64,64,8,6,0,0,0))
                rgba += chunk(b'IDAT', zlib.compress(row*64)) + chunk(b'IEND', b'')
                atomic(package / 'background.png', rgba)
                layout.update({'background-color':'#0000FF', 'background-image':'background.png'})
                write(package / 'layout.json', layout)
                _, image = revision(9)
                assert pixel(image,8,40) == (0,0,255), 'transparent PNG reveals color'
                r,g,b = pixel(image,40,40)
                assert 126 <= r <= 128 and g == 0 and 126 <= b <= 128, (r,g,b)
                assert pixel(image,0,0,centered=False) == (0,0,0), 'outside canvas stays black'
                layout['width'] = 321
                write(package / 'layout.json', layout)
                wait(lambda e: e['event']=='reload_rejected' and e['workshop_revision']==9 and '320x240' in e['reload_error'])
                layout['width'] = 65
                write(package / 'layout.json', layout)
                wait(lambda e: e['event']=='reload_rejected' and e['workshop_revision']==9 and 'match canvas' in e['reload_error'])
                layout.update({'width':80,'height':80,'background-color':'#008000'})
                layout.pop('background-image')
                write(package / 'layout.json', layout)
                _, image = revision(10)
                assert pixel(image,13,5,80,80) == (0,0,255), 'canvas remains centered after resizing'
                assert pixel(image,0,0,80,80) == (0,128,0), 'color-only canvas'
                assert pixel(image,0,0,centered=False) == (0,0,0)
                layout.update({'width':64,'height':64,'background-image':'background.png'})
                layout.pop('background-color')
                write(package / 'layout.json', layout)
                _, image = revision(11)
                assert pixel(image,8,40) == (0,0,0), 'image-only defaults to black'
                layout['components'] = [c for c in layout['components'] if c['name']!='icon']
                layout['containers'] = [{'x':12,'y':4,'components':[{'name':'icon'}]}]
                write(package/'layout.json',layout)
                _,image=revision(12)
                assert pixel(image,13,5)==(0,0,255)
                layout['containers'][0].update(x=20,y=8)
                write(package/'layout.json',layout)
                _,image=revision(13)
                assert pixel(image,13,5)==(0,0,0) and pixel(image,21,9)==(0,0,255)
                layout['containers'][0].pop('x');layout['containers'][0].pop('y')
                write(package/'layout.json',layout)
                _,image=revision(14)
                assert pixel(image,1,1)==(0,0,255)
                layout.pop('components');layout.pop('containers')
                write(package/'layout.json',layout)
                _,image=revision(15)
                assert pixel(image,1,1)==(0,0,0)
                sample['state'] = 'WAITING'
                atomic(root / 'sample-data.json', json.dumps(sample).encode())
                e, _ = revision(16)
                assert e['state'] == 'WAITING' and e['values'] == {}
                del sample['state']
                atomic(root / 'sample-data.json', json.dumps(sample).encode())
                e, _ = revision(17)
                assert e['state'] == 'WORKSHOP' and e['values']['energy'] == 3
                print('PASS: Workshop reload/recovery, relative containers, omitted coordinates, background-only layout and fixed 4:3 screen.')
            finally:
                if process.poll() is None:
                    process.terminate()
                process.wait(timeout=5)


if __name__ == '__main__':
    main()
