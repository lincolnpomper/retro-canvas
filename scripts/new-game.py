#!/usr/bin/env python3
"""Create a simulated-only game design package for the Workshop."""
import argparse
import json
import os
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def dump(value):
    return json.dumps(value, indent=2, ensure_ascii=False) + '\n'


def create_game(root, game_id, title, system, initials):
    if not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*', game_id):
        raise ValueError('Game ID must contain lowercase letters, digits and single hyphens.')
    if not re.fullmatch(r'[a-z0-9]+', system):
        raise ValueError('System must contain lowercase letters and digits.')
    if not title.strip() or any(c in title for c in '\n\r{}'):
        raise ValueError('Title must be nonempty, fit on one line and not contain braces.')
    composite_id = system + '-' + game_id
    index_path = root / 'profile/index.json'
    index = json.loads(index_path.read_text(encoding='utf-8'))
    if not isinstance(index.get('profiles'), dict):
        raise ValueError('Invalid assets index: profiles must be an object.')
    if not re.fullmatch(r'[A-Za-z]{2,3}', initials):
        raise ValueError('Game initials must contain two or three letters.')
    initials = initials.upper()
    legacy_initials = index.get('initials', {})
    if not isinstance(legacy_initials, dict) or any(not isinstance(value, str) for value in legacy_initials.values()):
        raise ValueError('Invalid assets index: initials must be an object of strings.')
    used_initials = set()
    for existing_id, layout_path in index['profiles'].items():
        profile_path = root / 'profile' / Path(layout_path).parent / 'profile.json'
        profile = json.loads(profile_path.read_text(encoding='utf-8')) if profile_path.is_file() else {}
        badge = profile.get('initials') or legacy_initials.get(existing_id)
        if badge is not None and not isinstance(badge, str):
            raise ValueError(f'Invalid initials in {profile_path}.')
        if not badge:
            parts = existing_id.split('-')[1:3]
            badge = ''.join(part[0] for part in parts if part)
        used_initials.add(badge.upper())
    if initials in used_initials:
        raise ValueError(f'Game initials {initials} are already in use; choose another abbreviation.')
    package = root / 'profile' / system / game_id
    sample = root / 'workshop/sample-data' / system / (composite_id + '.json')
    if composite_id in index['profiles'] or package.exists() or sample.exists():
        raise ValueError('Game ID, asset directory or sample data already exists; nothing was overwritten.')
    profile = {'id': composite_id, 'title': title, 'initials': initials, 'design_only': True}
    catalog = {'version': 1, 'profile': composite_id, 'components': {}}
    layout = {'$schema': '../../component-layout.schema.json', 'profile': composite_id,
              'width': 320, 'height': 240, 'background-color': '#090E16',
              'images': [], 'components': [], 'texts': [{'text': title, 'x': 8, 'y': 8, 'color': '#41DCE6'}], 'containers': []}
    # The Workshop requires a nonempty values object. This placeholder is not a game field.
    simulated = {'version': 1, 'profile': composite_id, 'title': title,
                 'values': {'placeholder': 0}}
    readme = ('# Component catalog\n\nThis package is a simulated design scaffold; it has no game memory support yet.\n\n'
              'The layout contains a title in `texts`. No dynamic components are available yet.\n\n'
              'Additional game fields require a developer to implement and validate a profile. '
              'Use `images` in the layout for decorative PNGs.\n\n'
              'See [the component guide](../../../assets/COMPONENTS.md).\n')
    made_package = made_sample = False
    temporary = None
    try:
        package.mkdir(parents=True)
        made_package = True
        for filename, content in [('profile.json', dump(profile)), ('components.json', dump(catalog)), ('layout.json', dump(layout)), ('components.md', readme)]:
            (package / filename).write_text(content, encoding='utf-8')
        sample.parent.mkdir(parents=True, exist_ok=True)
        with sample.open('x', encoding='utf-8') as stream:
            made_sample = True
            stream.write(dump(simulated))
        index['profiles'][composite_id] = f'{system}/{game_id}/layout.json'
        with tempfile.NamedTemporaryFile('w', encoding='utf-8', dir=index_path.parent, delete=False) as stream:
            temporary = Path(stream.name)
            os.chmod(temporary, index_path.stat().st_mode & 0o777)
            stream.write(dump(index))
        os.replace(temporary, index_path)
        temporary = None
    except Exception:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
        if made_sample:
            sample.unlink(missing_ok=True)
        if made_package:
            for file in package.iterdir():
                file.unlink()
            package.rmdir()
        raise
    return package, sample


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game_id', help='lowercase identifier, e.g. my-game')
    parser.add_argument('--system', required=True, help='system identifier, e.g. snes or gba')
    parser.add_argument('--title', help='display title (defaults to the identifier as words)')
    parser.add_argument('--initials', help='unique game abbreviation (2 or 3 letters), e.g. SMW')
    args = parser.parse_args()
    if args.initials is None:
        if not sys.stdin.isatty():
            parser.error('provide --initials when running without an interactive terminal')
        try:
            args.initials = input('Game initials (2 or 3 letters, unique): ').strip()
        except EOFError:
            parser.error('game initials are required')
    title = args.title or args.game_id.replace('-', ' ').title()
    try:
        package, sample = create_game(ROOT, args.game_id, title, args.system, args.initials)
    except (ValueError, OSError, json.JSONDecodeError) as error:
        parser.exit(1, f'Could not create game scaffold: {error}\n')
    print(f'Created {package.relative_to(ROOT)} and {sample.relative_to(ROOT)}')
    print('Simulated design only: no ROM identity, memory profile or live game support was created.')
    print(f'Run: ./scripts/workshop.sh {args.system}-{args.game_id}')
    print(f'Check: ./scripts/validate-layouts.sh profile/{args.system}/{args.game_id}/layout.json')


if __name__ == '__main__':
    main()
