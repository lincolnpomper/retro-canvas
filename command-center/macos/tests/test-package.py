#!/usr/bin/env python3
"""Inspect the installer and smoke-test its bundled renderer without a game."""
import importlib.util
import json
import os
import plistlib
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
verifier_path = ROOT / 'command-center/macos/verify-bundle.py'
spec = importlib.util.spec_from_file_location('verify_bundle', verifier_path)
verifier = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verifier)


def run(*args, **kwargs):
    return subprocess.run(args, check=True, text=True, capture_output=True, **kwargs)


def main(package):
    package = package.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix='retro-canvas-package-test-') as temporary:
        expanded = Path(temporary) / 'expanded'
        run('pkgutil', '--expand-full', str(package), str(expanded))
        distribution = ET.parse(expanded / 'Distribution').getroot()
        options = distribution.find('options')
        os_requirement = distribution.find('./volume-check/allowed-os-versions/os-version')
        if options is None or options.get('hostArchitectures') != 'arm64':
            raise ValueError('Installer does not require arm64')
        if os_requirement is None or os_requirement.get('min') != '27.2':
            raise ValueError('Installer does not require macOS 27.2')
        apps = list(expanded.glob('*.pkg/Payload/Retro Canvas Command Center.app'))
        if len(apps) != 1:
            raise ValueError(f'Expected one app payload, found {len(apps)}')
        app = apps[0]
        verifier.verify(app)
        workspace = app / 'Contents/Resources/Workspace'
        binary = app / 'Contents/Resources/bin/retro-canvas'
        profiles = json.loads((workspace / 'profile/index.json').read_text())['profiles']
        if not profiles:
            raise ValueError('Installer has no game profiles')
        env = {key: value for key, value in os.environ.items() if not key.startswith('DYLD_')}
        env['PATH'] = '/usr/bin:/bin:/usr/sbin:/sbin'
        for profile in profiles:
            run(str(binary), '--workshop', profile, '--headless', '--samples', '1', cwd=workspace, env=env, timeout=10)
            print(f'{profile}: packaged Workshop preview OK')
        choices = plistlib.loads(run('installer', '-showChoicesXML', '-pkg', str(package), '-target', '/').stdout.encode())
        def descendants(items):
            for item in items:
                yield item
                yield from descendants(item.get('childItems', []))
        selected = [item for item in descendants(choices) if item.get('choiceIdentifier') == 'org.retrocanvas.commandcenter']
        if len(selected) != 1 or not selected[0].get('choiceIsEnabled') or not selected[0].get('choiceIsSelected'):
            raise ValueError('Installer does not permit installation on this Mac')
        print('Installer requirements and local compatibility check OK')


if __name__ == '__main__':
    try:
        if len(sys.argv) != 2:
            raise ValueError('Usage: test-package.py PATH_TO_PKG')
        main(Path(sys.argv[1]))
    except (OSError, ValueError, subprocess.SubprocessError, ET.ParseError) as error:
        print(f'Package test failed: {error}', file=sys.stderr)
        if isinstance(error, subprocess.CalledProcessError):
            print(error.stderr, file=sys.stderr)
        sys.exit(1)
