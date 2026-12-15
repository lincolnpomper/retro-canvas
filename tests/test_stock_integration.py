import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class StockIntegrationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        base = Path(self.temp.name)
        self.root = base / 'data'
        self.root.mkdir()
        self.launcher = base / 'RA_launch.sh'
        self.original = b'#!/bin/sh\nprintf "original\\n"\n'
        self.launcher.write_bytes(self.original)
        self.launcher.chmod(0o755)
        (self.root / 'retro-canvas').write_text('test')
        (self.root / 'retro-canvas').chmod(0o755)
        managed = (ROOT / 'scripts/stock/retro-canvas-launch.sh').read_text()
        managed = managed.replace('/userdata/retro-canvas-stock', str(self.root))
        (self.root / 'retro-canvas-launch.sh').write_text(managed)
        manager = (ROOT / 'scripts/stock/manage-integration.sh').read_text()
        manager = manager.replace('/userdata/retro-canvas-stock', str(self.root))
        manager = manager.replace('/mnt/mod/ctrl/RA_launch.sh', str(self.launcher))
        manager = manager.replace('/userdata/.retro-canvas-integration-',
                                  str(base / '.retro-canvas-integration-'))
        self.manager = base / 'manage.sh'
        self.manager.write_text(manager)

    def run_manager(self, action):
        return subprocess.run(['/bin/sh', str(self.manager), action], capture_output=True, text=True)

    def test_enable_passthrough_disable_and_restore(self):
        self.assertEqual(self.run_manager('--enable').returncode, 0)
        self.assertEqual(self.run_manager('--enable').returncode, 0)
        result = subprocess.run(['/bin/sh', str(self.launcher), 'core', '/missing/game.sfc'],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('original', result.stdout)
        self.assertEqual(self.run_manager('--disable').returncode, 0)
        self.assertEqual(self.launcher.read_bytes(), self.original)
        self.assertEqual(self.launcher.stat().st_mode & 0o777, 0o755)

    def test_disable_refuses_to_replace_modified_launcher(self):
        self.assertEqual(self.run_manager('--enable').returncode, 0)
        self.launcher.write_text('changed by another tool\n')
        result = self.run_manager('--disable')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(self.launcher.read_text(), 'changed by another tool\n')
        self.assertEqual((self.root / 'original/RA_launch.sh').read_bytes(), self.original)

    def test_disable_refuses_a_modified_original_backup(self):
        self.assertEqual(self.run_manager('--enable').returncode, 0)
        (self.root / 'original/RA_launch.sh').write_text('modified backup\n')
        result = self.run_manager('--disable')
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(self.launcher.read_bytes(),
                         (self.root / 'retro-canvas-launch.sh').read_bytes())

    def test_disable_refuses_an_invalid_backup_hash(self):
        self.assertEqual(self.run_manager('--enable').returncode, 0)
        (self.root / 'original/RA_launch.sha256').write_text('')
        self.assertNotEqual(self.run_manager('--disable').returncode, 0)
        self.assertEqual(self.launcher.read_bytes(),
                         (self.root / 'retro-canvas-launch.sh').read_bytes())

    def test_staged_install_and_refusal_to_replace_different_files(self):
        stage = self.root.parent / '.retro-canvas-integration-test'
        stage.mkdir()
        for name in ('retro-canvas', 'retro-canvas-launch.sh'):
            (stage / name).write_bytes((self.root / name).read_bytes())
        (stage / 'manage-integration.sh').write_bytes(self.manager.read_bytes())
        result = subprocess.run(['/bin/sh', str(self.manager), '--install', str(stage)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(self.run_manager('--disable').returncode, 0)
        (stage / 'retro-canvas').write_text('different binary')
        result = subprocess.run(['/bin/sh', str(self.manager), '--install', str(stage)],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(self.launcher.read_bytes(), self.original)


if __name__ == '__main__':
    unittest.main()
