#!/usr/bin/env python3
"""Compare the new C++ validator with the existing reference during migration."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CLI = Path(os.environ.get('RETRO_CANVAS_CLI', ROOT / 'build/native/retro-canvas-cli'))
VALIDATOR = ROOT / 'scripts/internal/validate_layouts.py'

class ValidationParityTests(unittest.TestCase):
    def compare(self, workspace, game, layout, check_full=True):
        reference = subprocess.run(['python3', str(VALIDATOR), '--json', '--allow-overlap', 'reserve.box,reserve.item', '--assets-dir', str(workspace / 'profile'), '--sample-data-dir', str(workspace / 'workshop/sample-data'), str(layout)], capture_output=True, text=True)
        result = subprocess.run([str(CLI), '--workspace', str(workspace), 'validate', game, '--json'], capture_output=True, text=True)
        self.assertEqual(result.returncode, reference.returncode, (reference.stdout, result.stdout, result.stderr))
        if reference.returncode != 2:
            old, new = json.loads(reference.stdout), json.loads(result.stdout)
            if check_full:
                self.assertEqual(Path(new['layouts'][0]['layout']).resolve(), Path(old['layouts'][0]['layout']).resolve())
                new['layouts'][0]['layout'] = old['layouts'][0]['layout']
                self.assertEqual(new, old)
            else:
                for key in ('issues', 'allowed_overlaps'):
                    self.assertEqual([x['kind'] for x in new['layouts'][0][key]], [x['kind'] for x in old['layouts'][0][key]])

    def test_existing_games(self):
        for game, layout in json.loads((ROOT / 'profile/index.json').read_text())['profiles'].items():
            with self.subTest(game=game):
                self.compare(ROOT, game, ROOT / 'profile' / layout)

    def test_geometry_scenarios(self):
        cases = json.loads((ROOT / 'tests/fixtures/layout-scenarios.json').read_text())
        with tempfile.TemporaryDirectory(prefix='rc-validation-parity-') as directory:
            root = Path(directory); package = root / 'profile/test'; package.mkdir(parents=True)
            (root / 'workshop/sample-data').mkdir(parents=True)
            (root / 'profile/index.json').write_text(json.dumps({'version': 1, 'default': 'test/layout.json', 'profiles': {'layout-test':'test/layout.json'}}))
            shutil.copy2(ROOT / 'tests/fixtures/green.png', package / 'tile.png')
            definitions = {name: {'type':'image','file':'tile.png'} for name in ('one','two')}
            (package / 'components.json').write_text(json.dumps({'version':1,'profile':'layout-test','components':definitions}))
            layout = package / 'layout.json'
            for case in cases:
                with self.subTest(scenario=case['name']):
                    layout.write_text(json.dumps(case['layout']))
                    self.compare(root, 'layout-test', layout, check_full=False)
            # Corrupted PNGs must not pass just because their headers are readable.
            layout.write_text(json.dumps({'profile':'layout-test','width':64,'height':64,'components':[{'name':'one'}]}))
            image = package / 'tile.png'
            data = bytearray(image.read_bytes()); data[-1] ^= 1; image.write_bytes(data)
            self.compare(root, 'layout-test', layout)
            image.unlink()
            self.compare(root, 'layout-test', layout)

    def test_dynamic_unicode_text(self):
        with tempfile.TemporaryDirectory(prefix='rc-validation-text-') as directory:
            root = Path(directory); package = root / 'profile/test'; package.mkdir(parents=True)
            shared = root / 'profile/shared'; shared.mkdir()
            shutil.copy2(ROOT / 'profile/shared/font.png', shared / 'font.png')
            samples = root / 'workshop/sample-data'; samples.mkdir(parents=True)
            (samples / 'layout-test.json').write_text(json.dumps({'version':1,'profile':'layout-test','title':'Jogo','values':{'label':'ação','score':-1}}, ensure_ascii=False))
            (root / 'profile/index.json').write_text(json.dumps({'version':1,'default':'test/layout.json','profiles':{'layout-test':'test/layout.json'}}))
            (package / 'components.json').write_text(json.dumps({'version':1,'profile':'layout-test','components':{'label':{'type':'text','text':'{label} {score:hex4}','visible':'data'}}}))
            layout = package / 'layout.json'; layout.write_text(json.dumps({'profile':'layout-test','width':64,'height':64,'components':[{'name':'label'}]}))
            self.compare(root, 'layout-test', layout)

    def test_editor_names(self):
        with tempfile.TemporaryDirectory(prefix='rc-validation-names-') as directory:
            root = Path(directory); package = root / 'profile/test'; package.mkdir(parents=True)
            shared = root / 'profile/shared'; shared.mkdir()
            shutil.copy2(ROOT / 'profile/shared/font.png', shared / 'font.png')
            shutil.copy2(ROOT / 'tests/fixtures/green.png', package / 'tile.png')
            samples = root / 'workshop/sample-data'; samples.mkdir(parents=True)
            (samples / 'layout-test.json').write_text(json.dumps({'version':1,'profile':'layout-test','title':'Test','values':{}}))
            (root / 'profile/index.json').write_text(json.dumps({'version':1,'default':'test/layout.json','profiles':{'layout-test':'test/layout.json'}}))
            (package / 'components.json').write_text(json.dumps({'version':1,'profile':'layout-test','components':{}}))
            layout = package / 'layout.json'
            document = {'profile':'layout-test','width':64,'height':64,
                        'texts':[{'text':'TEST'}], 'images':[{'image':'tile.png','y':10}]}
            layout.write_text(json.dumps(document))
            baseline = subprocess.run([str(CLI), '--workspace', str(root), 'validate', 'layout-test', '--json'], capture_output=True, text=True)
            self.assertEqual(baseline.returncode, 0, baseline.stdout + baseline.stderr)
            for collection in ('texts', 'images'):
                for name in ('textTitle', 'a', 'a' * 48, '', 'Title', 'bad name', 'a' * 49, 42, None):
                    with self.subTest(collection=collection, name=name):
                        document[collection][0]['name'] = name
                        layout.write_text(json.dumps(document))
                        self.compare(root, 'layout-test', layout)
                        result = subprocess.run([str(CLI), '--workspace', str(root), 'validate', 'layout-test', '--json'], capture_output=True, text=True)
                        valid = isinstance(name, str) and name in ('textTitle', 'a', 'a' * 48)
                        self.assertEqual(result.returncode, 0 if valid else 2, result.stdout)
                        if valid:
                            self.assertEqual(json.loads(result.stdout), json.loads(baseline.stdout), 'editor metadata must not change validation geometry or IDs')
                del document[collection][0]['name']

if __name__ == '__main__': unittest.main()
