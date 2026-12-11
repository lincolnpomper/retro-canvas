#!/usr/bin/env python3
"""Check native PNG bounds and overlaps in component layouts. Python standard library only."""
import argparse
import itertools
import json
import re
import struct
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCREEN_WIDTH, SCREEN_HEIGHT = 320, 240
DATA_STATES = {'WORKSHOP', 'DEMO', 'LIVE', 'MAP', 'PAUSED'}
# Conservative bounds for the currently supported interpreters, also covering numbers
# longer than the current workshop save. These affect bitmap-text measurement only.
LIMITS = dict(energy=2099, max_energy=2099, missiles=999, max_missiles=999,
              supers=255, max_supers=255, power_bombs=255, max_power_bombs=255,
              reserve_energy=400, max_reserve_energy=400, area=255, room=65535,
              hours=999, minutes=59, seconds=59, lives=99, coins=99, score=9999990,
              time=999, dragon_coins=255, powerup=3, item_box=4, level=255, equipped_items=65535,
              equipped_beams=65535)


def read(path):
    with path.open(encoding='utf-8') as stream:
        return json.load(stream)


def integer(value, label, low=0, high=4096):
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f'{label}: expected integer in {low}..{high}')
    return value


def png_size(path):
    data = path.read_bytes()
    if not data.startswith(b'\x89PNG\r\n\x1a\n'):
        raise ValueError(f'{path}: invalid PNG signature')
    offset, size, ended = 8, None, False
    while offset < len(data):
        if offset + 12 > len(data):
            raise ValueError(f'{path}: truncated PNG chunk')
        length = struct.unpack_from('>I', data, offset)[0]
        kind = data[offset + 4:offset + 8]
        end = offset + 12 + length
        if end > len(data):
            raise ValueError(f'{path}: truncated PNG data')
        payload = data[offset + 8:offset + 8 + length]
        crc = struct.unpack_from('>I', data, offset + 8 + length)[0]
        if zlib.crc32(kind + payload) & 0xffffffff != crc:
            raise ValueError(f'{path}: PNG CRC mismatch in {kind!r}')
        if offset == 8:
            if kind != b'IHDR' or length != 13:
                raise ValueError(f'{path}: missing PNG IHDR')
            size = struct.unpack_from('>II', payload)
            for axis in size:
                integer(axis, str(path), 1)
        if kind == b'IEND':
            ended = True
            break
        offset = end
    if not size or not ended:
        raise ValueError(f'{path}: incomplete PNG')
    return size


def local_png(folder, name):
    relative = Path(name)
    if relative.is_absolute() or '..' in relative.parts or relative.suffix != '.png':
        raise ValueError(f'PNG must stay inside its package: {name}')
    path = (folder / relative).resolve(strict=True)
    if not path.is_relative_to(folder.resolve()):
        raise ValueError(f'PNG outside package: {name}')
    return path


def local_layout_package(assets, relative):
    path=(assets/relative).resolve(strict=True)
    if not path.is_relative_to(assets.resolve()):
        raise ValueError('layout package outside assets directory')
    return path.parent


def text_size(template, workshop):
    font_w, font_h = png_size(ROOT / 'profile/shared/font.png')
    alphabet = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 /:,-'
    if (font_w, font_h) != (len(alphabet) * 4, 5):
        raise ValueError('shared/font.png must keep the fixed 4x5 cell grid used by the bitmap font')
    cell_w = font_w // len(alphabet)
    values = dict(workshop['values'])
    variants = [values, {**values, **{k: v for k, v in LIMITS.items() if k in values}}]
    rendered = []
    for v in variants:
        fields = {**v, 'title': workshop['title'] + ' - SIMULATED',
                  'state': 'DISCONNECTED', 'error': 'WAITING FOR GAMEPLAY'}
        if len(workshop.get('error', '')) > len(fields['error']):
            fields['error'] = workshop['error']
        def bind(match):
            name, fmt = match.group(1).partition(':')[::2]
            value = fields[name]
            if fmt == 'hex4':
                return f'{int(value):04X}'
            if fmt == '02':
                return f'{int(value):02d}'
            if fmt:
                raise ValueError(f'unsupported text format: {fmt}')
            return str(value)
        rendered.append(re.sub(r'\{([^{}]+)\}', bind, template))
    return max(1, max(map(len, rendered)) * cell_w - 1), font_h


def boxes_for(layout_path, assets_dir=ROOT/'profile', sample_dir=ROOT/'workshop/sample-data'):
    layout = read(layout_path)
    if set(layout) - {'$schema','profile','width','height','background-color','background-image','images','components','texts','containers'}:
        raise ValueError('unknown layout property')
    if not isinstance(layout.get('profile'), str) or not layout['profile']:
        raise ValueError('profile must be a nonempty string')
    package = layout_path.parent
    if not (package/'components.json').exists() and (layout.get('images') or layout.get('components') or any(c.get('images') or c.get('components') for c in layout.get('containers',[]) if isinstance(c,dict)) or 'background-image' in layout):
        index=read(assets_dir/'index.json')
        package=local_layout_package(assets_dir,index['profiles'][layout['profile']])
    canvas = layout
    width = integer(canvas['width'], 'canvas width (fixed 320x240 screen)', 1, SCREEN_WIDTH)
    height = integer(canvas['height'], 'canvas height (fixed 320x240 screen)', 1, SCREEN_HEIGHT)
    color = canvas.get('background-color', '#000000')
    if not isinstance(color, str) or not re.fullmatch(r'#[0-9A-Fa-f]{6}([0-9A-Fa-f]{2})?', color):
        raise ValueError('background-color must be #RRGGBB or #RRGGBBAA')
    if 'background-image' in canvas:
        size = png_size(local_png(layout_path.parent if (layout_path.parent/canvas['background-image']).exists() else package, canvas['background-image']))
        if size != (width, height):
            raise ValueError(f'background-image PNG must match canvas {width}x{height}, got {size[0]}x{size[1]} (no stretching)')
    def collection(owner, key):
        result = owner.get(key, [])
        if not isinstance(result, list) or len(result)>256:
            raise ValueError(f'{key} must be an array of at most 256 entries')
        return result
    placements = []
    text_definitions = {}
    def editor_name(entry):
        if 'name' in entry and (not isinstance(entry['name'], str) or not re.fullmatch(r'[a-z][A-Za-z0-9]{0,47}', entry['name'])):
            raise ValueError('editor name must be 1..48 alphanumeric characters starting with a lowercase letter')
    def append_texts(entries, parent_x=0, parent_y=0):
        for entry in entries:
            if not isinstance(entry, dict) or set(entry)-{'name','text','x','y','color','visible'} or not isinstance(entry.get('text'),str):
                raise ValueError('texts require text and allow name, x, y, color and visible')
            editor_name(entry)
            if '{' in entry['text'] or '}' in entry['text']:
                raise ValueError('layout texts must be fixed; use components for dynamic text')
            color = entry.get('color','#FFFFFF')
            if not isinstance(color,str) or not re.fullmatch(r'#[0-9A-Fa-f]{6}([0-9A-Fa-f]{2})?', color):
                raise ValueError('text color must be #RRGGBB or #RRGGBBAA')
            name = f'__text_{len(text_definitions)}'
            text_definitions[name] = {'type':'text', **{key: value for key, value in entry.items() if key != 'name'}}
            placements.append((name, parent_x+integer(entry.get('x',0),name+'.x',0,SCREEN_WIDTH-1),
                               parent_y+integer(entry.get('y',0),name+'.y',0,SCREEN_HEIGHT-1), None))
    def append(instances, parent_x=0, parent_y=0, decorative=False):
        for instance in instances:
            key = 'image' if decorative else 'name'
            if not isinstance(instance, dict) or set(instance)-({key,'name','x','y','align'} if decorative else {key,'x','y'}) or key not in instance:
                raise ValueError(f'{"images" if decorative else "components"} require {key} and optional x and y')
            if decorative:
                editor_name(instance)
            value = instance[key]
            if not isinstance(value, str) or not value:
                raise ValueError(f'{key} must be a nonempty string')
            image = value if decorative else None
            name = f'__image_{sum(1 for p in placements if p[3] is not None)}' if decorative else value
            x = integer(instance.get('x',0), name+'.x', 0, SCREEN_WIDTH-1)
            y = integer(instance.get('y',0), name+'.y', 0, SCREEN_HEIGHT-1)
            x, y = parent_x+x, parent_y+y
            if decorative and 'align' in instance:
                align = instance['align']
                if align not in ('horizontal','vertical','both'):
                    raise ValueError('image align must be horizontal, vertical or both')
                if (align in ('horizontal','both') and 'x' in instance) or (align in ('vertical','both') and 'y' in instance):
                    raise ValueError('image coordinate conflicts with alignment')
                w, h = png_size(local_png(package, image))
                if w > width or h > height:
                    raise ValueError('aligned image exceeds canvas')
                if align in ('horizontal','both'): x = (width-w)//2
                if align in ('vertical','both'): y = (height-h)//2
            placements.append((name, x, y, image))
    append(collection(layout,'images'), decorative=True)
    append(collection(layout,'components'))
    append_texts(collection(layout,'texts'))
    for container in collection(layout,'containers'):
        if not isinstance(container,dict) or set(container)-{'x','y','images','components','texts'}:
            raise ValueError('containers allow only x, y, images, components and texts; nesting is not supported')
        x = integer(container.get('x',0),'container.x',0,SCREEN_WIDTH-1)
        y = integer(container.get('y',0),'container.y',0,SCREEN_HEIGHT-1)
        append(collection(container,'images'),x,y,decorative=True)
        append(collection(container,'components'),x,y)
        append_texts(collection(container,'texts'),x,y)
    if len(placements)>256:
        raise ValueError('layout exceeds 256 components')
    catalog = read(package/'components.json') if (package/'components.json').exists() else {'components':{}}
    if 'profile' in catalog and catalog['profile']!=layout['profile']:
        raise ValueError('layout and catalog profile mismatch')
    if any(d.get('type') == 'text' and '{' not in d.get('text','') for d in catalog['components'].values()):
        raise ValueError('fixed text belongs in layout texts')
    workshop = None
    boxes, seen = [], set()
    for name,x,y,image in placements:
        if name in seen:
            raise ValueError(f'duplicate component: {name}')
        seen.add(name)
        definition = {'type': 'image', 'file': image, 'visible': 'always'} if image is not None else (text_definitions[name] if name in text_definitions else catalog['components'][name])
        kind = definition['type']
        conditions = {}
        if 'when' in definition:
            conditions[definition['when']['field']] = definition['when']['equals']
        visibility = definition.get('visible', 'data' if kind in ('image_bar', 'state_image') else 'always')
        if visibility not in ('data', 'empty', 'always'):
            raise ValueError(f'{name}: invalid visibility')
        candidates = []
        if kind == 'text':
            if workshop is None:
                sample_name = layout['profile'] + '.json'
                matches = ([sample_dir / sample_name] if (sample_dir / sample_name).is_file() else []) + sorted(p / sample_name for p in sample_dir.iterdir() if p.is_dir() and (p / sample_name).is_file())
                if len(matches) != 1:
                    raise ValueError(f"sample data missing or ambiguous: {layout['profile']}")
                workshop = read(matches[0])
            w, h = text_size(definition['text'], workshop)
            candidates.append((w, h, conditions, 'shared/font.png'))
        elif kind == 'state_image':
            for value, filename in definition['states'].items():
                field = definition['field']
                if field in conditions and conditions[field] != int(value):
                    continue
                w, h = png_size(local_png(package, filename))
                candidates.append((w, h, {**conditions, field: int(value)}, filename))
        elif kind in ('image', 'image_bar'):
            filename = definition['file']
            w, h = png_size(local_png(package, filename))
            if kind == 'image_bar' and png_size(local_png(package, definition['empty_file'])) != (w, h):
                raise ValueError(f'{name}: full and empty PNG sizes differ')
            candidates.append((w, h, conditions, filename))
        else:
            raise ValueError(f'{name}: unknown component type {kind}')
        for w, h, when, filename in candidates:
            boxes.append(dict(component=name, x=x, y=y, width=w, height=h,
                              when=when, visible=visibility, file=filename, decorative=image is not None))
    return (width, height), boxes


def simultaneous(a, b):
    if {a['visible'], b['visible']} == {'data', 'empty'}:
        return False
    # Conditional item variants also require valid game data.
    if (a['when'] and b['visible'] == 'empty') or (b['when'] and a['visible'] == 'empty'):
        return False
    return all(k not in b['when'] or v == b['when'][k] for k, v in a['when'].items())


def inspect(layout_path, allowed, assets_dir=ROOT/'profile', sample_dir=ROOT/'workshop/sample-data'):
    (width, height), boxes = boxes_for(layout_path,assets_dir,sample_dir)
    result = dict(layout=str(layout_path), canvas=[width, height], screen=[SCREEN_WIDTH, SCREEN_HEIGHT],
                  canvas_origin=[(SCREEN_WIDTH-width)//2, (SCREEN_HEIGHT-height)//2],
                  components=len({b['component'] for b in boxes}), issues=[], allowed_overlaps=[])
    for box in boxes:
        if box['x'] < 0 or box['y'] < 0 or box['x'] + box['width'] > width or box['y'] + box['height'] > height:
            result['issues'].append(dict(kind='outside_canvas', component=box['component'], box=box))
    reported = set()
    for a, b in itertools.combinations(boxes, 2):
        pair = tuple(sorted((a['component'], b['component'])))
        if a['component'] == b['component'] or pair in reported or not simultaneous(a, b):
            continue
        left, top = max(a['x'], b['x']), max(a['y'], b['y'])
        right = min(a['x'] + a['width'], b['x'] + b['width'])
        bottom = min(a['y'] + a['height'], b['y'] + b['height'])
        if right > left and bottom > top:
            reported.add(pair)
            overlap = dict(kind='overlap', components=list(pair),
                           intersection=[left, top, right - left, bottom - top], boxes=[a, b])
            result['allowed_overlaps' if a['decorative'] or b['decorative'] or pair in allowed else 'issues'].append(overlap)
    return result


def self_test():
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
    with tempfile.TemporaryDirectory() as temp:
        folder = Path(temp)
        png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 8, 8, 8, 2, 0, 0, 0))
        png += chunk(b'IDAT', zlib.compress((b'\0' + b'\xff\0\0' * 8) * 8)) + chunk(b'IEND', b'')
        (folder / 'tile.png').write_bytes(png)
        defs = {name: dict(type='image', file='tile.png', visible='data') for name in ['one', 'two']}
        (folder / 'components.json').write_text(json.dumps(dict(components=defs)))
        layout = dict(profile='test', width=64, height=64, components=[dict(name='one'), dict(name='two', x=8)])
        path = folder / 'layout.json'
        def run():
            path.write_text(json.dumps(layout))
            return inspect(path, set())['issues']
        assert not run(), 'touching edges must be allowed'
        layout['components'][1]['x'] = 7
        assert any(x['kind'] == 'overlap' for x in run()), 'one-pixel overlap must be detected'
        layout['components'][1]['x'] = 60
        assert any(x['kind'] == 'outside_canvas' for x in run()), 'PNG over edge must be detected'
        layout['components'][1]['x'] = 0
        defs['one']['when'] = dict(field='item_box', equals=1)
        defs['two']['when'] = dict(field='item_box', equals=2)
        (folder / 'components.json').write_text(json.dumps(dict(components=defs)))
        assert not run(), 'mutually exclusive items must not collide'
        layout['components'] = []
        assert not run(), 'empty layouts are valid'
        for definition in defs.values():
            definition.pop('when',None)
        (folder/'components.json').write_text(json.dumps(dict(components=defs)))
        layout['components'] = [dict(name='one',x=8)]
        layout['containers'] = [dict(x=8,components=[dict(name='two')])]
        assert any(x['kind']=='overlap' for x in run()), 'collisions across direct and grouped components'
        layout['containers'][0]['x']=16
        assert not run(), 'container itself has no collision box'
        layout.pop('components')
        assert not run(), 'container-only layout and omitted child y'
        layout['containers'].append(dict(x=16,components=[dict(name='one')]))
        assert any(x['kind']=='overlap' for x in run()), 'collisions between different containers'
        layout['containers'].pop()
        layout['containers'][0]['x']=60
        assert any(x['kind']=='outside_canvas' for x in run()), 'bounds include parent offset'
        layout.pop('containers')
        assert not run(), 'background-only layout with omitted collections'
        layout['containers']=[{}]
        assert not run(), 'empty container with omitted coordinates and components'
        layout.pop('containers')
        layout.update({'width':8,'height':8,'background-color':'#123456','background-image':'tile.png'})
        assert not run(), 'background is a canvas layer, not a component collision'
        for change in ({'width': 321}, {'height': 241}, {'width': 9}, {'background-image': '../tile.png'}, {'background-color': 'invalid'}):
            original = dict(layout)
            layout.update(change)
            try:
                run()
            except (ValueError, OSError):
                pass
            else:
                raise AssertionError(f'invalid canvas accepted: {change}')
            layout = original
    print('PASS: validator self-test (relative containers, cross-group overlap, defaults, bounds, conditions, background PNG, fixed 4:3 screen)')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('layouts', nargs='*', type=Path)
    parser.add_argument('--assets-dir',type=Path,default=ROOT/'profile')
    parser.add_argument('--sample-data-dir',type=Path,default=ROOT/'workshop/sample-data')
    parser.add_argument('--json', action='store_true', help='machine-readable stdout')
    parser.add_argument('--allow-overlap', action='append', default=[], metavar='COMPONENT_A,COMPONENT_B')
    parser.add_argument('--self-test', action='store_true')
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return 0
    allowed = set()
    for pair in args.allow_overlap:
        names = pair.split(',')
        if len(names) != 2:
            parser.error('--allow-overlap expects two component names separated by comma')
        allowed.add(tuple(sorted(names)))
    layouts = args.layouts or sorted(args.assets_dir.glob('*/*/layout.json'))
    if not layouts:
        parser.error('no layouts found')
    reports, exit_code = [], 0
    for path in layouts:
        try:
            result = inspect(path, allowed,args.assets_dir,args.sample_data_dir)
            if result['issues']:
                exit_code = max(exit_code, 1)
        except (OSError, ValueError, KeyError, TypeError, struct.error) as error:
            result = dict(layout=str(path), error=str(error))
            exit_code = 2
        reports.append(result)
    if args.json:
        print(json.dumps(dict(ok=exit_code == 0, layouts=reports), indent=2, ensure_ascii=False))
    else:
        for result in reports:
            if 'error' in result:
                print(f"ERROR {result['layout']}: {result['error']}")
                continue
            print(f"{'FAIL' if result['issues'] else 'PASS'} {result['layout']} — {result['canvas'][0]}x{result['canvas'][1]}, {result['components']} components")
            for issue in result['issues'] + result['allowed_overlaps']:
                if issue['kind'] == 'outside_canvas':
                    b = issue['box']
                    print(f"  OUTSIDE {b['component']}: PNG {b['width']}x{b['height']} at ({b['x']},{b['y']})")
                else:
                    mark = 'ALLOWED OVERLAP' if issue in result['allowed_overlaps'] else 'OVERLAP'
                    print(f"  {mark} {' + '.join(issue['components'])}: intersection {issue['intersection']}")
        print(f"Result: {'PASS' if exit_code == 0 else 'FAIL'} ({len(reports)} layouts). Exit code {exit_code}.")
    return exit_code


if __name__ == '__main__':
    sys.exit(main())
