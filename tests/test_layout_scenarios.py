#!/usr/bin/env python3
"""The same layout scenarios as C++, checking resolved bounds and collisions."""
import json
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts/internal'))
from validate_layouts import boxes_for, inspect


class LayoutScenarios(unittest.TestCase):
    def test_shared_scenarios(self):
        cases=json.loads((ROOT/'tests/fixtures/layout-scenarios.json').read_text())
        with tempfile.TemporaryDirectory(prefix='layout-scenarios-') as directory:
            folder=Path(directory)
            shutil.copy2(ROOT/'tests/fixtures/green.png',folder/'tile.png')
            definitions={name:dict(type='image',file='tile.png') for name in ('one','two')}
            (folder/'components.json').write_text(json.dumps(dict(version=1,profile='layout-test',components=definitions)))
            path=folder/'layout.json'
            for case in cases:
                with self.subTest(scenario=case['name']):
                    path.write_text(json.dumps(case['layout']))
                    if case['reject'] and not case['issues']:
                        with self.assertRaises(ValueError): inspect(path,set())
                    else:
                        report=inspect(path,set())
                        self.assertEqual(sorted({i['kind'] for i in report['issues']}),case['issues'])
                        if case['name'] == 'decorative-image-overlap':
                            self.assertEqual(len(report['allowed_overlaps']), 1)
                        if not case['reject']:
                            _,boxes=boxes_for(path)
                            actual=[dict(name=b['component'],x=b['x'],y=b['y']) for b in boxes]
                            self.assertEqual(actual,case['positions'])


if __name__=='__main__':
    unittest.main()
