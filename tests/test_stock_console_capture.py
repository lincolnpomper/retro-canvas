import io
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


class StockConsoleCaptureTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        root = Path(self.temp.name)
        self.bin = root / 'bin'
        self.bin.mkdir()
        os_release = root / 'os-release'
        os_release.write_text('ID=buildroot\n')
        source = (ROOT / 'src/cli/capture_console.cpp').read_text()
        script = source.split('R"REMOTE(', 1)[1].split(')REMOTE"', 1)[0]
        self.script = script.replace('/etc/os-release', str(os_release)).replace(
            '/run/0-runtime-dir/wayland-1', str(root / 'no-wayland-socket'))
        self.command('modetest', 'printf "177 176 connected DSI-1\\n179 178 connected DSI-2\\n"')
        self.command('kmsgrab',
                     'printf "fb handle=1 size=2x1(%s)\\n" "${TEST_STRIDE:-8}" >&2\n'
                     'printf "%08d" "$2"')
        self.command('ffmpeg',
                     '[ "$1" = -nostdin ] || exit 1\n'
                     'while [ "$#" -gt 0 ]; do\n'
                     '  if [ "$1" = -i ]; then shift; input=$1; fi\n'
                     '  last=$1; shift\n'
                     'done\n'
                     'cp "$input" "$last"')
        self.env = {**os.environ, 'PATH': f'{self.bin}:/usr/bin:/bin:/usr/sbin:/sbin',
                    'COPYFILE_DISABLE': '1'}

    def command(self, name, body):
        path = self.bin / name
        path.write_text(f'#!/bin/sh\n{body}\n')
        path.chmod(0o755)

    def run_capture(self, **env):
        return subprocess.run(['/bin/sh', '-s'], input=self.script.encode(),
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                              env={**self.env, **env})

    def test_outputs_both_screens(self):
        result = self.run_capture()
        self.assertEqual(result.returncode, 0, result.stderr.decode())
        with tarfile.open(fileobj=io.BytesIO(result.stdout)) as archive:
            self.assertEqual(archive.getnames(), ['top.png', 'bottom.png'])
            self.assertEqual(archive.extractfile('top.png').read(), b'00000177')
            self.assertEqual(archive.extractfile('bottom.png').read(), b'00000179')

    def test_rejects_unsupported_framebuffer_stride(self):
        result = self.run_capture(TEST_STRIDE='16')
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'Unsupported DSI-1 capture format', result.stderr)


if __name__ == '__main__':
    unittest.main()
