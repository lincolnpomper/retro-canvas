import importlib.util
import plistlib
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location('verify_bundle', ROOT / 'command-center/macos/verify-bundle.py')
verify_bundle = importlib.util.module_from_spec(spec)
spec.loader.exec_module(verify_bundle)


class BundleVerificationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='bundle-verification-')
        self.addCleanup(self.temp.cleanup)
        self.app = Path(self.temp.name) / 'App.app'
        contents = self.app / 'Contents'
        for directory in ('MacOS', 'Resources/bin', 'Frameworks'):
            (contents / directory).mkdir(parents=True, exist_ok=True)
        (contents / 'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'App', 'LSMinimumSystemVersion': '27.2'}))
        for name in ('MacOS/App', 'Resources/bin/retro-canvas', 'Frameworks/libexample.dylib'):
            (contents / name).touch()
        self.arch = 'arm64'
        self.minimum = '27.2'
        self.extra_dependency = ''

    def fake_run(self, *args):
        if args[0] == 'lipo': return self.arch
        if args[0] == 'codesign': return ''
        if args[1] == '-l': return f'cmd LC_BUILD_VERSION\n platform 1\n minos {self.minimum}\n sdk 27.2\n'
        path = Path(args[-1])
        own = '\t@executable_path/../../Frameworks/libexample.dylib (compatibility version 1.0.0, current version 1.0.0)\n' if path.suffix == '.dylib' else ''
        return f'{path}:\n' + own + '\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1.0.0)\n' + self.extra_dependency

    def verify(self):
        with patch.object(verify_bundle, 'run', side_effect=self.fake_run):
            verify_bundle.verify(self.app)

    def test_rejects_newer_os_and_wrong_architecture(self):
        self.verify()
        self.minimum = '27.3'
        with self.assertRaisesRegex(ValueError, 'newer'): self.verify()
        self.minimum = '27.2'; self.arch = 'x86_64'
        with self.assertRaisesRegex(ValueError, 'arm64'): self.verify()

    def test_rejects_unbundled_dependency(self):
        self.extra_dependency = '\t/opt/homebrew/lib/libexternal.dylib (compatibility version 1.0.0, current version 1.0.0)\n'
        with self.assertRaisesRegex(ValueError, 'external dependency'): self.verify()

if __name__ == '__main__': unittest.main()
