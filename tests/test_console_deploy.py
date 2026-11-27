import hashlib
import json
import importlib.util
import tarfile
import tempfile
import unittest
from unittest.mock import patch
import zipfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path);result=importlib.util.module_from_spec(spec);spec.loader.exec_module(result);return result
deploy=module('deploy',ROOT/'scripts/deploy-console.py')
installer=module('installer',ROOT/'tools/rocknix/install-test-port.py')


class ConsoleDeployTests(unittest.TestCase):
    def test_launcher_configures_integer_scaling_with_four_three_aspect(self):
        launcher=(ROOT/'scripts/internal/test-console.sh').read_text()
        config=launcher.split('cat > "$session/retroarch.cfg" <<CONFIG\n',1)[1].split('\nCONFIG',1)[0]
        self.assertIn('aspect_ratio_index = "0"',config)
        self.assertIn('video_force_aspect = "true"',config)
        self.assertIn('video_scale_integer = "true"',config)

    def test_deploy_uses_existing_binary_by_default_and_build_is_explicit(self):
        args=['deploy-console.py','--host','console','--game','snes-super-metroid','--rom','/game.sfc']
        with patch('sys.argv',args), patch.object(deploy,'check_arm64',side_effect=ValueError('checked')) as check, patch.object(deploy,'build') as build:
            with self.assertRaisesRegex(ValueError,'checked'): deploy.main()
            check.assert_called_once_with(ROOT/'build/rocknix/retro-canvas')
            build.assert_not_called()
        with patch('sys.argv',args+['--build']), patch.object(deploy.shutil,'which',return_value='/usr/bin/tool'), patch.object(deploy,'run'), patch.object(deploy,'build',side_effect=ValueError('building')) as build:
            with self.assertRaisesRegex(ValueError,'building'): deploy.main()
            build.assert_called_once_with('retro-canvas-build:lua54-ubuntu24.04')
        with patch('sys.argv',args+['--build','--binary','other']), patch('sys.stderr'):
            with self.assertRaises(SystemExit): deploy.main()

    def test_missing_binary_explains_how_to_build(self):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaisesRegex(ValueError,'--build'):
                deploy.check_arm64(Path(folder)/'missing')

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
            for game in ('gba-metroid-fusion', 'snes-super-metroid', 'snes-super-mario-world'):
                info=deploy.resolve_game(game)
                with self.subTest(game=game):
                    archive=folder/(game+'.tar.gz');deploy.bundle(archive,binary,game)
                    with tarfile.open(archive) as tar:
                        names=tar.getnames()
                        system = info['system']
                        base = 'profile/'+system+'/'+info['package']+'/'
                        self.assertIn(base+'layout.json', names)
                        self.assertIn(base+'profile.json', names)
                        self.assertIn(base+info['package']+'.lua', names)
                        self.assertFalse(any(n.startswith(('workshop/','local/','tests/')) or n.endswith(('.srm','.gba','.sfc','.smc')) for n in names))
                        self.assertEqual(len([n for n in names if n.endswith('/layout.json')]),1)
                        self.assertNotIn(b'\r\n',tar.extractfile('scripts/test-console.sh').read())

    def test_discovers_new_game_and_reports_missing_files(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder)
            for directory in ('profile/gba/new-game','profile/shared','scripts/internal','tools/rocknix'):
                (root/directory).mkdir(parents=True)
            (root/'profile/gba/new-game/profile.json').write_text(json.dumps(dict(id='gba-new-game',title='New Game',sha1='a'*40,interpreter='new-game.lua')))
            (root/'profile/gba/new-game/components.json').write_text(json.dumps(dict(components={'icon':dict(file='icon.png')})))
            with patch.object(deploy,'ROOT',root):
                with self.assertRaises(ValueError) as error: deploy.resolve_game('gba-new-game')
                for name in ('layout.json','new-game.lua','icon.png','font.png'):
                    self.assertIn(name,str(error.exception))
                for name in ('profile/gba/new-game/layout.json','profile/gba/new-game/new-game.lua','profile/gba/new-game/icon.png','profile/shared/font.png','scripts/internal/test-console.sh','tools/rocknix/install-test-port.py'):
                    (root/name).touch()
                info=deploy.resolve_game('gba-new-game')
                self.assertEqual((info['system'],info['core']),('gba','mgba'))
                with self.assertRaisesRegex(ValueError,'not found'): deploy.resolve_game('gba-unknown-game')
                with self.assertRaisesRegex(ValueError,'Invalid game ID'): deploy.resolve_game('../escape')

    def test_rom_is_required_for_all_games(self):
        for game in ('snes-super-metroid', 'gba-metroid-fusion', 'snes-super-mario-world', 'gba-metroid-zero-mission'):
            with self.subTest(game=game), patch('sys.argv', ['deploy-console.py', '--host', 'console', '--game', game]), patch('sys.stderr'):
                with self.assertRaises(SystemExit) as error:
                    deploy.main()
                self.assertEqual(error.exception.code, 2)

    def test_local_save_is_packaged_and_isolated(self):
        with tempfile.TemporaryDirectory() as folder:
            folder=Path(folder); binary=folder/'binary';binary.write_bytes(b'fixture')
            source=folder/'save with spaces.srm';source.write_bytes(b'original test save')
            archive=folder/'payload.tar.gz';deploy.bundle(archive,binary,'snes-super-metroid',source)
            with tarfile.open(archive) as tar:
                self.assertEqual(tar.extractfile('test-input/initial.srm').read(),source.read_bytes())
                tar.extractall(folder/'installed')
            request=dict(save=None,local_save=True,save_candidates=[])
            chosen=Path(installer.select_save(request,folder/'installed'))
            self.assertEqual(chosen.read_bytes(),source.read_bytes())
            request['save']='/other/save.srm'
            with self.assertRaisesRegex(ValueError,'Conflicting'):installer.select_save(request,folder/'installed')
            chosen.unlink();request['save']=None
            with self.assertRaisesRegex(ValueError,'Save not found'):installer.select_save(request,folder/'installed')
            self.assertEqual(source.read_bytes(),b'original test save')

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
