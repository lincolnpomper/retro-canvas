import importlib.util
import json
import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('retro_settings', ROOT / 'scripts/internal/settings.py')
settings = importlib.util.module_from_spec(spec)
spec.loader.exec_module(settings)


class SharedSettingsTests(unittest.TestCase):
    def test_defaults_overrides_and_invalid_file(self):
        self.assertEqual(settings.defaults()['workspace'], str(Path.home() / 'Documents/Retro-Canvas'))
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / 'settings.json'
            self.assertEqual(settings.read_settings(file), settings.defaults())
            screenshots = str(Path(folder) / 'screens with spaces')
            file.write_text(json.dumps({'screenshots': screenshots, 'console_host': 'test-console'}))
            result = settings.read_settings(file)
            self.assertEqual(result['screenshots'], screenshots)
            self.assertEqual(result['console_host'], 'test-console')
            self.assertEqual(result['workspace'], settings.defaults()['workspace'])
            file.write_text(json.dumps({'screenshots': 'relative/path'}))
            with self.assertRaises(ValueError): settings.read_settings(file)
            file.write_text('{broken')
            with self.assertRaises(ValueError): settings.read_settings(file)

    def test_capture_scripts_delegate_to_native_cli(self):
        # Settings and capture behavior are covered by the native CLI tests. The
        # compatibility wrappers must pass arguments through without Python.
        with tempfile.TemporaryDirectory(prefix='retro capture wrappers ') as folder:
            root = Path(folder)
            scripts = root / 'scripts'; scripts.mkdir()
            binary_dir = root / 'build/native'; binary_dir.mkdir(parents=True)
            cli = binary_dir / 'retro-canvas-cli'
            cli.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\nexit 7\n')
            cli.chmod(0o755)
            helper = binary_dir / 'screenshot-logical-size'
            helper.write_text('#!/bin/sh\nexit 0\n'); helper.chmod(0o755)
            for name in ('screenshot-rgdsplus.sh', 'screenshot-retroarch-and-canvas-macos.sh'):
                shutil.copy(ROOT / 'scripts' / name, scripts)
            console = subprocess.run(['bash', str(scripts / 'screenshot-rgdsplus.sh')], capture_output=True, text=True)
            self.assertEqual(console.returncode, 7)
            self.assertEqual(console.stdout.splitlines(), ['capture', 'console'])
            session = str(root / 'session with spaces')
            mac = subprocess.run(['bash', str(scripts / 'screenshot-retroarch-and-canvas-macos.sh'), session], capture_output=True, text=True)
            self.assertEqual(mac.returncode, 7)
            self.assertEqual(mac.stdout.splitlines(), ['capture', 'mac', '--session', session])
            invalid = subprocess.run(['bash', str(scripts / 'screenshot-rgdsplus.sh'), 'unexpected'], capture_output=True, text=True)
            self.assertEqual(invalid.returncode, 2)

    def test_workshop_uses_configured_workspace(self):
        with tempfile.TemporaryDirectory(prefix='retro workspace ') as folder:
            root = Path(folder); scripts = root / 'scripts'; internal = scripts / 'internal'; internal.mkdir(parents=True)
            workspace = root / 'design workspace'; (workspace / 'scripts').mkdir(parents=True); (workspace / 'build/native').mkdir(parents=True)
            build = workspace / 'scripts/build-macos.sh'; build.write_text('#!/bin/sh\nexit 0\n'); build.chmod(0o755)
            companion = workspace / 'build/native/retro-canvas'; companion.write_text('#!/bin/sh\npwd\nprintf "%s\\n" "$@"\n'); companion.chmod(0o755)
            cfg = root / 'settings.json'; cfg.write_text(json.dumps({'workspace':str(workspace)}))
            helper = (ROOT / 'scripts/internal/settings.py').read_text().replace("path = path or Path.home() / 'Library/Application Support/Retro Canvas/settings.json'", f'path = path or Path({str(cfg)!r})')
            (internal / 'settings.py').write_text(helper); shutil.copy(ROOT/'scripts/workshop.sh', scripts)
            result = subprocess.run(['bash', str(scripts/'workshop.sh'), 'snes-super-metroid', '--scale', '2'], capture_output=True, text=True, check=True)
            self.assertEqual(Path(result.stdout.splitlines()[0]).resolve(), workspace.resolve())
            self.assertIn('snes-super-metroid', result.stdout)

if __name__ == '__main__': unittest.main()
