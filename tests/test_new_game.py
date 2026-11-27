#!/usr/bin/env python3
"""Exercise the generated package and refuse destructive scaffolding."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class NewGameTest(unittest.TestCase):
    def test_scaffold_and_existing_files(self):
        with tempfile.TemporaryDirectory(prefix='retro-new-game-') as folder:
            root = Path(folder)
            (root / 'scripts').mkdir()
            (root / 'profile').mkdir()
            (root / 'workshop/sample-data').mkdir(parents=True)
            shutil.copy2(ROOT / 'scripts/new-game.py', root / 'scripts/new-game.py')
            (root / 'scripts/internal').mkdir()
            shutil.copy2(ROOT / 'scripts/internal/validate_layouts.py', root / 'scripts/internal/validate_layouts.py')
            shutil.copytree(ROOT / 'profile/shared', root / 'profile/shared')
            (root / 'profile/index.json').write_text(json.dumps({'version': 1, 'default': 'existing/layout.json', 'profiles': {}}))
            cmd = [sys.executable, str(root / 'scripts/new-game.py'), 'example-game', '--system', 'gba', '--title', 'Example Game']
            result = subprocess.run(cmd, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn('Simulated design only', result.stdout)
            layout = root / 'profile/gba/example-game/layout.json'
            sample = root / 'workshop/sample-data/gba/gba-example-game.json'
            self.assertEqual(json.loads((root / 'profile/index.json').read_text())['profiles']['gba-example-game'], 'gba/example-game/layout.json')
            self.assertFalse((root / 'profile/gba/example-game/profile.json').exists())
            self.assertNotIn('scenarios', json.loads(sample.read_text()))
            validate = subprocess.run([sys.executable, str(root / 'scripts/internal/validate_layouts.py'), str(layout)], capture_output=True, text=True)
            self.assertEqual(validate.returncode, 0, validate.stderr + validate.stdout)
            binary = ROOT / 'build/native/retro-canvas'
            if binary.exists():
                env = {**os.environ, 'SDL_VIDEODRIVER': 'dummy', 'SDL_RENDER_DRIVER': 'software'}
                run = subprocess.run([str(binary), '--assets-dir', str(root / 'profile'), '--workshop', 'gba-example-game',
                                      '--sample-data', str(sample), '--seconds', '1'], cwd=root, env=env, capture_output=True, text=True)
                self.assertEqual(run.returncode, 0, run.stderr)
            same_name = subprocess.run([sys.executable, str(root / 'scripts/new-game.py'), 'example-game', '--system', 'snes'], capture_output=True, text=True)
            self.assertEqual(same_name.returncode, 0, same_name.stderr)
            self.assertTrue((root / 'profile/snes/example-game/layout.json').is_file())
            self.assertIn('snes-example-game', json.loads((root / 'profile/index.json').read_text())['profiles'])
            before = layout.read_bytes()
            self.assertNotEqual(subprocess.run(cmd, capture_output=True).returncode, 0)
            self.assertEqual(before, layout.read_bytes())
            invalid = subprocess.run([sys.executable, str(root / 'scripts/new-game.py'), '../outside', '--system', 'gba'], capture_output=True)
            self.assertNotEqual(invalid.returncode, 0)
            self.assertFalse((root / 'outside').exists())


if __name__ == '__main__':
    unittest.main()
