#!/usr/bin/env python3
"""List or delete saved test sessions. Original ROMs and saves are outside this directory."""
import argparse
import os
import re
import shutil
import subprocess
from pathlib import Path

SESSION_NAME = re.compile(r'session-\d{8}-\d{6}-\d{6}-[a-z0-9_]{8}')


def candidates(data):
    if not data.is_dir():
        return []
    return sorted(p for p in data.iterdir()
                  if SESSION_NAME.fullmatch(p.name) and p.is_dir() and not p.is_symlink())


def assert_idle():
    ps = subprocess.run(['ps', '-axo', 'pid=,comm='], check=True, capture_output=True, text=True)
    active = []
    for line in ps.stdout.splitlines():
        parts = line.strip().split(None, 1)
        if len(parts) == 2 and Path(parts[1]).name in {'RetroArch', 'retroarch', 'retro-canvas'}:
            active.append(line.strip())
    if active:
        raise SystemExit('Close the running game/companion before cleaning:\n' + '\n'.join(active))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true', help='delete listed sessions and their contents; no backup is created')
    args = parser.parse_args()
    data = Path(os.environ.get('RETRO_CANVAS_DATA_DIR', str(Path.home() / 'Documents/Retro-Canvas/testing'))).expanduser().resolve()
    targets = candidates(data)
    print(f'{len(targets)} saved test sessions in {data}.')
    for target in targets:
        print('  ' + target.name)
    if not args.apply:
        print('Preview only. --apply deletes these sessions, including their copied saves and progress.')
        return
    assert_idle()
    for target in targets:
        shutil.rmtree(target)
    print(f'Deleted {len(targets)} sessions. Source ROMs and saves were not modified.')


if __name__ == '__main__':
    main()
