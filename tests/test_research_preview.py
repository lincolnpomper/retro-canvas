import json
import subprocess
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class ResearchPreviewTests(unittest.TestCase):
    def test_research_layout_never_supplies_simulated_values(self):
        command = [str(ROOT / 'build/native/retro-canvas'), '--headless', '--samples', '1',
                   '--port', '55991', '--initial-profile', 'gba-fire-emblem-sacred-stones']
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=10)
        self.assertEqual(result.returncode, 0, result.stderr)
        sample = json.loads(result.stdout.strip().splitlines()[-1])
        self.assertEqual(sample['values'], {})
        self.assertFalse(sample['simulated'])

    def test_unknown_profile_is_rejected(self):
        result = subprocess.run([str(ROOT / 'build/native/retro-canvas'), '--headless',
                                 '--samples', '1', '--initial-profile', 'not-a-game'],
                                cwd=ROOT, capture_output=True, text=True, timeout=10)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('no layout for profile', result.stderr)


if __name__ == '__main__':
    unittest.main()
