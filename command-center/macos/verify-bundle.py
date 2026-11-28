#!/usr/bin/env python3
"""Fail if packaged Mach-O binaries exceed the declared macOS or CPU support."""
import argparse
import plistlib
import re
import subprocess
import sys
from pathlib import Path


def version(value):
    if not re.fullmatch(r'\d+(?:\.\d+){0,2}', value):
        raise ValueError(f'Invalid macOS version: {value}')
    return tuple(int(part) for part in (value.split('.') + ['0', '0'])[:3])


def run(*args):
    return subprocess.run(args, check=True, text=True, capture_output=True).stdout


def verify(app, required_version='27.2'):
    contents = app / 'Contents'
    with (contents / 'Info.plist').open('rb') as file:
        info = plistlib.load(file)
    declared = info.get('LSMinimumSystemVersion', '')
    if version(declared) != version(required_version):
        raise ValueError(f'Info.plist declares macOS {declared}, expected {required_version}')
    main = contents / 'MacOS' / info['CFBundleExecutable']
    companion = contents / 'Resources/bin/retro-canvas'
    framework_dir = contents / 'Frameworks'
    libs = sorted(framework_dir.glob('*.dylib'))
    if not libs:
        raise ValueError('No bundled libraries found')
    for binary in [main, companion, *libs]:
        if not binary.is_file():
            raise ValueError(f'Missing binary: {binary}')
        architectures = run('lipo', '-archs', str(binary)).strip().split()
        if architectures != ['arm64']:
            raise ValueError(f'{binary.name}: expected arm64 only, found {architectures}')
        load_commands = run('otool', '-l', str(binary))
        match = re.search(r'\bminos\s+(\d+(?:\.\d+){0,2})', load_commands)
        if not match:
            raise ValueError(f'{binary.name}: missing macOS deployment target')
        if version(match.group(1)) > version(declared):
            raise ValueError(f'{binary.name}: requires macOS {match.group(1)}, newer than {declared}')
        dependencies = re.findall(r'^\s+(.+?) \(compatibility version ', run('otool', '-L', str(binary)), re.MULTILINE)
        if binary in libs:
            dependencies = dependencies[1:]  # The first entry of a dylib is its own install name.
        for dependency in dependencies:
            if dependency.startswith(('/usr/lib/', '/System/Library/')):
                continue
            prefix = '@executable_path/../../Frameworks/'
            if binary != main and dependency.startswith(prefix):
                library = dependency[len(prefix):]
                if Path(library).name == library and (framework_dir / library).is_file():
                    continue
            raise ValueError(f'{binary.name}: unresolved or external dependency: {dependency}')
        print(f'{binary.name}: arm64, macOS {match.group(1)}, dependencies OK')
    run('codesign', '--verify', '--deep', '--strict', str(app))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('app', type=Path)
    args = parser.parse_args()
    try:
        verify(args.app)
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        print(f'Bundle verification failed: {error}', file=sys.stderr)
        sys.exit(1)
