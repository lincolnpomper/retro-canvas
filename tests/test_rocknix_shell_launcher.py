import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class RocknixShellLauncherTests(unittest.TestCase):
    def test_install_rolls_back_known_experimental_hook_when_activation_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            storage = root / 'native'
            es = root / 'emulationstation'
            hook = es / 'scripts/game-start/retro-canvas-normal-probe.sh'
            hook.parent.mkdir(parents=True)
            legacy = ('#!/bin/sh\nexec python3 /storage/retro-canvas-experiment/'
                      'rocknix-normal-probe.py "$@"\n')
            hook.write_text(legacy)
            stage = root / 'retro-canvas-integration-test'
            stage.mkdir()
            (stage / 'retro-canvas').write_text('#!/bin/sh\n')
            script = (Path(__file__).resolve().parents[1] /
                      'scripts/rocknix/retro-canvas-launch.sh').read_text()
            script = script.replace('root=/storage/retro-canvas-native', f"root='{storage}'")
            script = script.replace('es_dir=/storage/.config/emulationstation', f"es_dir='{es}'")
            script = script.replace('/storage/.cache/retro-canvas-integration-*',
                                    f'{root}/retro-canvas-integration-*')
            script = script.replace('retroarch_config=/storage/.config/retroarch/retroarch.cfg',
                                    f"retroarch_config='{root / 'missing.cfg'}'")
            launcher = stage / 'retro-canvas-launch.sh'
            launcher.write_text(script)
            result = subprocess.run(['/bin/sh', str(launcher), '--install-rocknix', str(stage)],
                                    capture_output=True)
            self.assertNotEqual(result.returncode, 0)
            self.assertEqual(hook.read_text(), legacy)
            self.assertFalse((storage / 'integration').exists())
            self.assertFalse((storage / 'experimental-hook.saved').exists())

    def test_managed_override_is_reversible_and_preserves_modified_files(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            es = root / 'emulationstation'
            es.mkdir()
            retroarch = root / 'retroarch.cfg'
            retroarch.write_text('other = "unchanged"\nnetwork_cmd_bind_address = "0.0.0.0"\n')
            system = root / 'system.cfg'
            system.write_text('other=value\nrocknix.bottomscreen.type=vc\n')
            canvas = root / 'integration/retro-canvas'
            canvas.parent.mkdir()
            canvas.write_text('#!/bin/sh\n')
            canvas.chmod(0o700)
            script = (Path(__file__).resolve().parents[1] /
                      'scripts/rocknix/retro-canvas-launch.sh').read_text()
            script = script.replace('root=/storage/retro-canvas-native', f"root='{root}'")
            script = script.replace('es_dir=/storage/.config/emulationstation', f"es_dir='{es}'")
            script = script.replace('retroarch_config=/storage/.config/retroarch/retroarch.cfg',
                                    f"retroarch_config='{retroarch}'")
            script = script.replace('system_config=/storage/.config/system/configs/system.cfg',
                                    f"system_config='{system}'")
            launcher = root / 'launcher.sh'
            launcher.write_text(script)
            def invoke(action):
                return subprocess.run(['/bin/sh', str(launcher), action], capture_output=True)
            override = es / 'es_systems_zz_retro_canvas.cfg'
            self.assertEqual(invoke('--enable-rocknix').returncode, 0)
            self.assertIn('network_cmd_bind_address = "127.0.0.1"', retroarch.read_text())
            self.assertIn('rocknix.bottomscreen.type=off', system.read_text())
            original = override.read_text()
            self.assertIn('<name>gba</name>', original)
            self.assertIn('<name>snes</name>', original)
            self.assertNotEqual(invoke('--enable-rocknix').returncode, 0)
            override.write_text(original + '<!-- user change -->\n')
            self.assertNotEqual(invoke('--disable-rocknix').returncode, 0)
            self.assertTrue(override.exists())
            override.write_text(original)
            system.write_text('other=changed\nrocknix.bottomscreen.type=user-choice\n')
            self.assertNotEqual(invoke('--disable-rocknix').returncode, 0)
            self.assertTrue(override.exists())
            self.assertIn('user-choice', system.read_text())
            system.write_text('other=changed\nrocknix.bottomscreen.type=off\n')
            self.assertEqual(invoke('--disable-rocknix').returncode, 0)
            self.assertFalse(override.exists())
            self.assertIn('network_cmd_bind_address = "0.0.0.0"', retroarch.read_text())
            self.assertIn('rocknix.bottomscreen.type=vc', system.read_text())
            self.assertIn('other=changed', system.read_text())
            retroarch.write_text('other = "unchanged"\n')
            system.write_text('other=changed\n')
            self.assertEqual(invoke('--enable-rocknix').returncode, 0)
            self.assertEqual(invoke('--disable-rocknix').returncode, 0)
            self.assertEqual(retroarch.read_text(), 'other = "unchanged"\n')
            self.assertEqual(system.read_text(), 'other=changed\n')
            retroarch.write_text('network_cmd_bind_address = "127.0.0.1"\n'
                                 'network_cmd_bind_address = "0.0.0.0"\n')
            self.assertNotEqual(invoke('--enable-rocknix').returncode, 0)
            self.assertFalse(override.exists())
            retroarch.write_text('network_cmd_bind_address = "127.0.0.1"\n')
            hook = es / 'scripts/game-start/retro-canvas-normal-probe.sh'
            hook.parent.mkdir(parents=True)
            hook.write_text('existing hook')
            self.assertNotEqual(invoke('--enable-rocknix').returncode, 0)
            self.assertEqual(hook.read_text(), 'existing hook')

    def test_unknown_game_uses_original_arguments_and_exit_status(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            original = root / 'original.sh'
            original.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > "$TEST_ARGUMENTS"\nexit 7\n')
            original.chmod(0o700)
            script = (Path(__file__).resolve().parents[1] /
                      'scripts/rocknix/retro-canvas-launch.sh').read_text()
            script = script.replace('root=/storage/retro-canvas-native', f"root='{root}'")
            script = script.replace('original=/usr/bin/runemu.sh', f"original='{original}'")
            launcher = root / 'launcher.sh'
            launcher.write_text(script)
            arguments = root / 'arguments'
            result = subprocess.run(['/bin/sh', str(launcher), '/roms/my game.sfc', '-Psnes',
                                     '--core=snes9x'],
                                    env={**os.environ, 'TEST_ARGUMENTS': str(arguments)},
                                    check=False)
            self.assertEqual(result.returncode, 7)
            self.assertEqual(arguments.read_text().splitlines(),
                             ['/roms/my game.sfc', '-Psnes', '--core=snes9x'])


if __name__ == '__main__':
    unittest.main()
