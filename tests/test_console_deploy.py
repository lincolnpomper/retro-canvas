import hashlib
import importlib.util
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path);result=importlib.util.module_from_spec(spec);spec.loader.exec_module(result);return result
deploy=module('deploy',ROOT/'scripts/deploy-console.py')
installer=module('installer',ROOT/'tools/rocknix/install-test-port.py')


class ConsoleDeployTests(unittest.TestCase):
    def test_target_architecture(self):
        with tempfile.TemporaryDirectory() as folder:
            binary=Path(folder)/'binary'
            header=bytearray(20);header[:6]=b'\x7fELF\x02\x01';header[18:20]=(183).to_bytes(2,'little');binary.write_bytes(header)
            deploy.check_arm64(binary)
            for wrong in (b'MZWindows',b'\xcf\xfa\xed\xfeMac',b'\x7fELF\x02\x01'+bytes(14)):
                binary.write_bytes(wrong)
                with self.assertRaises(ValueError):deploy.check_arm64(binary)

    def test_per_game_packages_exclude_test_data_and_other_games(self):
        with tempfile.TemporaryDirectory(prefix='deploy path with spaces ') as folder:
            folder=Path(folder);binary=folder/'test binary';binary.write_bytes(b'fixture')
            for game,info in deploy.GAMES.items():
                with self.subTest(game=game):
                    archive=folder/(game+'.tar.gz');deploy.bundle(archive,binary,game)
                    with tarfile.open(archive) as tar:
                        names=tar.getnames()
                        self.assertIn('assets/'+('gba' if info['ext']=='gba' else 'snes')+'/'+info['package']+'/layout.json',names)
                        self.assertIn('profiles/'+('gba' if info['ext']=='gba' else 'snes')+'/'+info['profile']+'.json',names)
                        system = 'gba' if info['ext']=='gba' else 'snes'
                        self.assertIn('profiles/'+system+'/'+info['profile']+'.lua', names)
                        self.assertFalse(any(n.startswith(('workshop/','local/','tests/')) or n.endswith(('.srm','.gba','.sfc','.smc')) for n in names))
                        self.assertEqual(len([n for n in names if n.endswith('/layout.json')]),1)
                        self.assertNotIn(b'\r\n',tar.extractfile('scripts/test-console.sh').read())

    def test_rom_hash_inside_zip_with_spaced_filename(self):
        with tempfile.TemporaryDirectory() as folder:
            folder=Path(folder);data=b'ROM fixture';expected=hashlib.sha1(data).hexdigest()
            rom=folder/'game.sfc';rom.write_bytes(data);installer.check_rom(rom,expected)
            archive=folder/'ROM with spaces.zip'
            with zipfile.ZipFile(archive,'w') as zip:zip.writestr('Some Game (USA).sfc',data)
            installer.check_rom(archive,expected)
            with self.assertRaises(ValueError):installer.check_rom(archive,'0'*40)
            with zipfile.ZipFile(archive,'a') as zip:zip.writestr('duplicate.sfc',data)
            with self.assertRaises(ValueError):installer.check_rom(archive,expected)


if __name__=='__main__':unittest.main()
