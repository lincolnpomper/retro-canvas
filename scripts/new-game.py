#!/usr/bin/env python3
"""Create a simulated-only game design package for the Workshop."""
import argparse
import json
import os
import re
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def dump(value):
    return json.dumps(value, indent=2, ensure_ascii=False) + '\n'


def create_game(root, game_id, title, system):
    if not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*', game_id):
        raise ValueError('Game ID must contain lowercase letters, digits and single hyphens.')
    if not re.fullmatch(r'[a-z0-9]+(?:-[a-z0-9]+)*', system):
        raise ValueError('System must contain lowercase letters, digits and single hyphens.')
    if not title.strip() or '\n' in title or '\r' in title:
        raise ValueError('Title must be nonempty and fit on one line.')
    index_path = root / 'assets/index.json'
    index = json.loads(index_path.read_text(encoding='utf-8'))
    if not isinstance(index.get('profiles'), dict):
        raise ValueError('Invalid assets index: profiles must be an object.')
    package = root / 'assets' / system / game_id
    sample = root / 'workshop/sample-data' / system / (game_id + '.json')
    if game_id in index['profiles'] or package.exists() or any((root / 'workshop/sample-data').glob('*/' + game_id + '.json')) or (root / 'workshop/sample-data' / (game_id + '.json')).exists():
        raise ValueError('Game ID, asset directory or sample data already exists; nothing was overwritten.')
    catalog = {'version': 1, 'profile': game_id, 'components': {
        'game.title': {'type': 'text', 'text': '{title}', 'color': '#41DCE6', 'visible': 'always',
                       'description': 'Game title'}}}
    layout = {'$schema': '../../component-layout.schema.json', 'profile': game_id,
              'width': 320, 'height': 240, 'background-color': '#090E16',
              'images': [], 'components': [{'name': 'game.title', 'x': 8, 'y': 8}], 'containers': []}
    # The Workshop requires a nonempty values object. This placeholder is not a game field.
    simulated = {'version': 1, 'profile': game_id, 'title': title,
                 'values': {'placeholder': 0}, 'scenarios': {'normal': {}}}
    readme = ('# Component catalog\n\nThis package is a simulated design scaffold; it has no game memory support yet.\n\n'
              '| Component | Description |\n| --- | --- |\n| `game.title` | Game title |\n\n'
              'Additional game fields require a developer to implement and validate a profile. '
              'Use `images` in the layout for decorative PNGs.\n\n'
              'See [the component guide](../../COMPONENTS.md).\n')
    made_package = made_sample = False
    temporary = None
    try:
        package.mkdir(parents=True)
        made_package = True
        for filename, content in [('components.json', dump(catalog)), ('layout.json', dump(layout)), ('components.md', readme)]:
            (package / filename).write_text(content, encoding='utf-8')
        sample.parent.mkdir(parents=True, exist_ok=True)
        with sample.open('x', encoding='utf-8') as stream:
            made_sample = True
            stream.write(dump(simulated))
        index['profiles'][game_id] = f'{system}/{game_id}/layout.json'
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
    args = parser.parse_args()
    title = args.title or args.game_id.replace('-', ' ').title()
    try:
        package, sample = create_game(ROOT, args.game_id, title, args.system)
    except (ValueError, OSError, json.JSONDecodeError) as error:
        parser.exit(1, f'Could not create game scaffold: {error}\n')
    print(f'Created {package.relative_to(ROOT)} and {sample.relative_to(ROOT)}')
    print('Simulated design only: no ROM identity, memory profile or live game support was created.')
    print(f'Run: ./scripts/workshop.sh {args.game_id}')
    print(f'Check: ./scripts/validate-layouts.sh assets/{args.system}/{args.game_id}/layout.json')


if __name__ == '__main__':
    main()
