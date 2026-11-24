import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class CleanSessionsTests(unittest.TestCase):
    def test_preview_and_deletion_only_target_session_directories(self):
        with tempfile.TemporaryDirectory(prefix='clean sessions ') as folder:
            root = Path(folder)
            data = root / 'testing'
            data.mkdir()
            session = data / 'session-20261124-123456-123456-abcdefgh'
            session.mkdir()
            (session / 'game.srm').write_bytes(b'progress')
            unrelated = data / 'session-not-a-test'
            unrelated.mkdir()
            source = root / 'test-data' / 'save.srm'
            source.parent.mkdir()
            source.write_bytes(b'original')
            link = data / 'session-20261124-123457-123456-abcdefgh'
            link.symlink_to(source.parent, target_is_directory=True)
            fakebin = root / 'bin'
            fakebin.mkdir()
            ps = fakebin / 'ps'
            ps.write_text('#!/bin/sh\nexit 0\n')
            ps.chmod(0o755)
            env = {**os.environ, 'RETRO_CANVAS_DATA_DIR': str(data), 'PATH': str(fakebin) + os.pathsep + os.environ['PATH']}
            command = [sys.executable, str(ROOT / 'scripts/internal/clean_runs.py')]
            subprocess.run(command, env=env, check=True, capture_output=True, text=True)
            self.assertTrue(session.exists())
            subprocess.run(command + ['--apply'], env=env, check=True, capture_output=True, text=True)
            self.assertFalse(session.exists())
            self.assertTrue(unrelated.exists())
            self.assertTrue(link.is_symlink())
            self.assertEqual(source.read_bytes(), b'original')
            self.assertEqual(sorted(p.name for p in data.iterdir()), [link.name, unrelated.name])


if __name__ == '__main__':
    unittest.main()
