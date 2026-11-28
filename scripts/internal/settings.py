#!/usr/bin/env python3
"""Read the shared Command Center and command-line settings."""
import json
import re
import sys
from pathlib import Path


def defaults():
    home = Path.home()
    base = home / 'Documents/Retro-Canvas'
    return {
        'workspace': str(base),
        'layout_projects': str(base / 'layout-projects'),
        'test_sessions': str(base / 'testing'),
        'screenshots': str(base / 'screenshots'),
        'console_host': 'rgdsplus.local',
        'retroarch': '/Applications/RetroArch.app/Contents/MacOS/RetroArch',
        'retroarch_cores': str(home / 'Library/Application Support/RetroArch/cores'),
    }


def read_settings(path=None):
    path = path or Path.home() / 'Library/Application Support/Retro Canvas/settings.json'
    result = defaults()
    try:
        with path.open(encoding='utf-8') as f:
            values = json.load(f)
    except FileNotFoundError:
        return result
    if not isinstance(values, dict):
        raise ValueError('Settings must be a JSON object')
    for key, value in values.items():
        if key not in result:
            continue
        if not isinstance(value, str) or not value.strip() or '\n' in value or '\r' in value or '\0' in value:
            raise ValueError(f'Invalid setting: {key}')
        if key != 'console_host' and not Path(value).is_absolute():
            raise ValueError(f'Setting {key} must be an absolute path')
        if key == 'console_host' and (not re.fullmatch(r'[A-Za-z0-9_@.:-]+', value) or value.startswith('-')):
            raise ValueError('Invalid setting: console_host')
        result[key] = value
    return result


if __name__ == '__main__':
    try:
        if len(sys.argv) != 2 or sys.argv[1] not in defaults():
            raise ValueError('Usage: settings.py SETTING')
        print(read_settings()[sys.argv[1]])
    except (OSError, ValueError, json.JSONDecodeError) as error:
        print(f'Cannot read Retro Canvas settings: {error}', file=sys.stderr)
        sys.exit(1)
