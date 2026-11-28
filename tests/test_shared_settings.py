import importlib.util
import io
import json
import os
import shlex
import shutil
import struct
import subprocess
import tarfile
import tempfile
import unittest
import zlib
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

    def test_console_capture_reads_shared_settings(self):
        with tempfile.TemporaryDirectory(prefix='retro settings ') as folder:
            root = Path(folder)
            scripts = root / 'scripts'
            internal = scripts / 'internal'
            internal.mkdir(parents=True)
            cfg = root / 'settings.json'
            screenshots = root / 'my screenshots'
            cfg.write_text(json.dumps({'screenshots': str(screenshots), 'console_host': 'test-console'}))
            helper = (ROOT / 'scripts/internal/settings.py').read_text().replace("path = path or Path.home() / 'Library/Application Support/Retro Canvas/settings.json'", f'path = path or Path({str(cfg)!r})')
            (internal / 'settings.py').write_text(helper)
            shutil.copy(ROOT / 'scripts/screenshot-rgdsplus.sh', scripts)
            archive = root / 'screens.tar'
            with tarfile.open(archive, 'w') as tar:
                for name in ('top.png', 'bottom.png'):
                    content = b'fixture'
                    info = tarfile.TarInfo(name); info.size = len(content)
                    tar.addfile(info, io.BytesIO(content))
            fakebin = root / 'bin'; fakebin.mkdir()
            ssh = fakebin / 'ssh'
            ssh.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > '+repr(str(root/'ssh-args'))+'\ncat '+repr(str(archive))+'\n')
            ssh.chmod(0o755)
            sips = fakebin / 'sips'; sips.write_text('#!/bin/sh\nprintf "pixelWidth: 1024\\npixelHeight: 768\\n"\n'); sips.chmod(0o755)
            env = {**os.environ, 'PATH': str(fakebin) + os.pathsep + os.environ['PATH']}
            result = subprocess.run(['bash', str(scripts / 'screenshot-rgdsplus.sh')], env=env, capture_output=True, text=True, check=True)
            self.assertIn('test-console', (root / 'ssh-args').read_text())
            self.assertEqual(len(list(screenshots.glob('screenshot-*-top.png'))), 1)
            self.assertEqual(len(list(screenshots.glob('screenshot-*-bottom.png'))), 1)
            self.assertIn(str(screenshots), result.stdout)

    def test_mac_capture_uses_configured_workspace_and_folders(self):
        with tempfile.TemporaryDirectory(prefix='retro mac settings ') as folder:
            root = Path(folder)
            scripts = root / 'scripts'; internal = scripts / 'internal'; internal.mkdir(parents=True)
            workspace = root / 'work space'; (workspace / 'build/native').mkdir(parents=True)
            sessions = root / 'sessions'; session = sessions / 'session-20261127-123456-123456-abcdefgh'
            (session / 'captures').mkdir(parents=True); (session / 'port.txt').write_text('55357')
            shots = root / 'my shots'; marker = root / 'called'
            retroarch = root / 'RetroArch'; retroarch.write_text('#!/bin/sh\necho called > '+repr(str(marker))+'\n'); retroarch.chmod(0o755)
            companion = workspace / 'build/native/retro-canvas'; companion.write_text('#!/bin/sh\nexit 7\n'); companion.chmod(0o755)
            cfg = root / 'settings.json'
            cfg.write_text(json.dumps({'workspace':str(workspace),'test_sessions':str(sessions),'screenshots':str(shots),'retroarch':str(retroarch)}))
            helper = (ROOT / 'scripts/internal/settings.py').read_text().replace("path = path or Path.home() / 'Library/Application Support/Retro Canvas/settings.json'", f'path = path or Path({str(cfg)!r})')
            (internal / 'settings.py').write_text(helper)
            shutil.copy(ROOT / 'scripts/screenshot-retroarch-and-canvas-macos.sh', scripts)
            result = subprocess.run(['bash', str(scripts/'screenshot-retroarch-and-canvas-macos.sh')], capture_output=True, text=True)
            self.assertEqual(result.returncode, 7, result.stderr)
            self.assertTrue(marker.exists())
            self.assertTrue(shots.is_dir())

    def test_mac_capture_uses_explicit_active_session(self):
        def png(width, height):
            def chunk(kind, data):
                return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)
            raw = (b'\0' + b'\x33\x66\x99' * width) * height
            return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b'')
        with tempfile.TemporaryDirectory(prefix='retro active capture ') as folder:
            root = Path(folder); scripts = root / 'scripts'; internal = scripts / 'internal'; internal.mkdir(parents=True)
            workspace = root / 'work space'; (workspace / 'build/native').mkdir(parents=True)
            sessions = root / 'sessions'; session = sessions / 'session-20261127-123456-123456-abcdefgh'
            (session / 'captures').mkdir(parents=True); (session / 'port.txt').write_text('55357')
            (session / 'game-geometry.txt').write_text('240 160 1\n')
            newer = sessions / 'session-20261128-123456-123456-abcdefgh'; newer.mkdir()
            shots = root / 'my shots'
            top = root / 'source top.png'; top.write_bytes(png(240, 160))
            bottom = root / 'source bottom.png'; bottom.write_bytes(png(320, 240))
            retroarch = root / 'RetroArch'; retroarch.write_text('#!/bin/sh\ncp '+shlex.quote(str(top))+' '+shlex.quote(str(session/'captures/game.png'))+'\n'); retroarch.chmod(0o755)
            companion = workspace / 'build/native/retro-canvas'; companion.write_text('#!/bin/sh\nwhile [ "$#" -gt 0 ]; do if [ "$1" = --capture-dir ]; then mkdir -p "$2"; cp '+shlex.quote(str(bottom))+' "$2/panel.png"; exit 0; fi; shift; done\nexit 1\n'); companion.chmod(0o755)
            fakebin = root / 'bin'; fakebin.mkdir()
            swift = fakebin / 'swift'; swift.write_text('#!/bin/sh\ncp "$2" "$3"\n'); swift.chmod(0o755)
            cfg = root / 'settings.json'; cfg.write_text(json.dumps({'workspace':str(workspace),'test_sessions':str(sessions),'screenshots':str(shots),'retroarch':str(retroarch)}))
            helper = (ROOT / 'scripts/internal/settings.py').read_text().replace("path = path or Path.home() / 'Library/Application Support/Retro Canvas/settings.json'", f'path = path or Path({str(cfg)!r})')
            (internal / 'settings.py').write_text(helper); shutil.copy(ROOT/'scripts/screenshot-retroarch-and-canvas-macos.sh', scripts)
            env = {**os.environ, 'PATH': str(fakebin) + os.pathsep + os.environ['PATH']}
            result = subprocess.run(['bash', str(scripts/'screenshot-retroarch-and-canvas-macos.sh'), str(session)], env=env, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(len(list(shots.glob('screenshot-*-top.png'))), 1)
            self.assertEqual(len(list(shots.glob('screenshot-*-bottom.png'))), 1)
            self.assertIn(str(shots), result.stdout)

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
