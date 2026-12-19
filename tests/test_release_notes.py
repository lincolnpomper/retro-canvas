import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / 'scripts/release-notes.sh'


class ReleaseNotesTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.repo = self.root / 'repo'
        self.repo.mkdir()
        self.git('init', '-q')
        self.git('config', 'user.name', 'Release Test')
        self.git('config', 'user.email', 'release-test@example.invalid')
        self.git('config', 'commit.gpgsign', 'false')
        self.bin = self.root / 'bin'
        self.bin.mkdir()
        gh = self.bin / 'gh'
        gh.write_text('#!/bin/sh\n'
                      '[ "${TEST_GH_FAIL:-0}" != 1 ] || exit 1\n'
                      'printf "%s\\n" "${TEST_RELEASE_TAGS:-}"\n')
        gh.chmod(0o755)
        self.env = {**os.environ, 'PATH': f'{self.bin}:{os.environ.get("PATH", "")}',
                    'TEST_RELEASE_TAGS': ''}

    def git(self, *args):
        return subprocess.check_output(['git', '-C', str(self.repo), *args], text=True).strip()

    def commit(self, subject, body=''):
        command = ['commit', '--allow-empty', '-q', '-m', subject]
        if body:
            command += ['-m', body]
        self.git(*command)
        return self.git('rev-parse', 'HEAD')

    def notes(self, *args, env=None, check=True):
        return subprocess.run(['/bin/bash', str(SCRIPT), *args], cwd=self.repo,
                              env=env or self.env, capture_output=True, text=True, check=check)

    def test_candidate_includes_all_first_parent_commits_since_stable(self):
        self.commit('Old version')
        self.git('tag', 'v0.6.0')
        main_branch = self.git('branch', '--show-current')
        self.git('switch', '-q', '-c', 'unrelated')
        self.commit('Unrelated branch')
        self.git('tag', 'v9.0.0')
        self.git('switch', '-q', main_branch)
        self.commit('First change', 'First detailed description.')
        self.commit('Second change', 'Second detailed description.')
        self.git('tag', 'v0.7.0-rc.1')
        env = {**self.env, 'TEST_RELEASE_TAGS': 'v0.6.0\nv0.7.0-rc.1\nv9.0.0'}
        notes = self.notes('candidate', 'HEAD', '12.1', env=env).stdout
        self.assertNotIn('Old version', notes)
        self.assertNotIn('Unrelated branch', notes)
        self.assertLess(notes.index('First change'), notes.index('Second change'))
        self.assertIn('First detailed description.', notes)
        self.assertIn('Second detailed description.', notes)
        self.assertIn('Build: 12.1', notes)

    def test_empty_history_since_release_and_first_release(self):
        self.commit('Initial change', 'Initial details')
        self.git('tag', 'v0.1.0')
        initial = self.notes('candidate', 'HEAD', '1.1').stdout
        self.assertIn('Initial change', initial)
        env = {**self.env, 'TEST_RELEASE_TAGS': 'v0.1.0'}
        same = self.notes('candidate', 'HEAD', '1.2', env=env).stdout
        self.assertIn('No new commits since the previous stable release.', same)
        self.assertNotIn('Initial details', same)

    def test_stable_preserves_edited_notes_but_removes_candidate_metadata(self):
        self.commit('Feature', 'Details')
        candidate = self.notes('candidate', 'HEAD', '7.1').stdout
        candidate = candidate.replace('Details', 'Edited release notes')
        file = self.root / 'candidate.md'
        file.write_text(candidate)
        result = self.notes('stable', 'v0.7.0-rc.1', str(file)).stdout
        self.assertIn('Edited release notes', result)
        self.assertNotIn('This is not a stable release.', result)
        self.assertNotIn('Build: 7.1', result)
        self.assertIn('Stable release promoted from v0.7.0-rc.1.', result)

    def test_legacy_notes_and_invalid_markers(self):
        file = self.root / 'candidate.md'
        file.write_text('Release candidate for testing. This is not a stable release.\n\n'
                        'Manually written changes.\n')
        legacy = self.notes('stable', 'v0.6.0-rc.1', str(file)).stdout
        self.assertNotIn('This is not a stable release.', legacy)
        self.assertIn('Manually written changes.', legacy)
        file.write_text('Notes\n<!-- retro-canvas-candidate-metadata:start -->\n')
        invalid = self.notes('stable', 'v0.6.0-rc.1', str(file), check=False)
        self.assertNotEqual(invalid.returncode, 0)
        self.assertIn('markers are invalid', invalid.stderr)

    def test_release_lookup_failure_stops_generation(self):
        self.commit('Feature')
        result = self.notes('candidate', 'HEAD', '1.1',
                            env={**self.env, 'TEST_GH_FAIL': '1'}, check=False)
        self.assertNotEqual(result.returncode, 0)

    def test_promotion_uses_edited_candidate_notes_and_checks_assets(self):
        self.commit('Previous release')
        self.git('tag', 'v0.6.0')
        candidate_sha = self.commit('New feature', 'Detailed change')
        self.git('tag', 'v0.7.0-rc.1')
        origin = self.root / 'origin.git'
        subprocess.run(['git', 'init', '--bare', '-q', str(origin)], check=True)
        self.git('remote', 'add', 'origin', str(origin))
        self.git('push', '-q', 'origin', 'HEAD', 'refs/tags/v0.7.0-rc.1')

        scripts = self.repo / 'scripts'
        scripts.mkdir()
        shutil.copy2(SCRIPT, scripts / 'release-notes.sh')
        candidate = self.notes('candidate', 'HEAD', '7.1',
                               env={**self.env, 'TEST_RELEASE_TAGS': 'v0.6.0'}).stdout
        candidate_file = self.root / 'candidate.md'
        candidate_file.write_text(candidate.replace('Detailed change', 'Edited by the maintainer'))

        assets = self.root / 'assets'
        assets.mkdir()
        names = ['RetroCanvas-macOS-arm64.pkg', 'RetroCanvas-0.7.0-Lite-x64.exe',
                 'RetroCanvas-0.7.0-Full-x64.exe']
        checksums = []
        for name in names:
            data = name.encode()
            (assets / name).write_bytes(data)
            checksums.append(f'{hashlib.sha256(data).hexdigest()}  {name}\n')
        (assets / 'SHA256SUMS.txt').write_text(''.join(checksums))
        gh = self.bin / 'gh'
        gh.write_text('''#!/usr/bin/env python3
import os, pathlib, shutil, sys
args = sys.argv[1:]
if args[:2] == ['release', 'view']:
    if args[args.index('--json') + 1] == 'body':
        print(pathlib.Path(os.environ['TEST_CANDIDATE']).read_text(), end='')
    else:
        print('true')
elif args[:2] == ['release', 'download']:
    target = pathlib.Path(args[args.index('--dir') + 1])
    for path in pathlib.Path(os.environ['TEST_ASSETS']).iterdir():
        shutil.copy2(path, target / path.name)
elif args[:2] == ['release', 'create']:
    pathlib.Path(os.environ['TEST_CREATED']).write_text('\\n'.join(args))
    shutil.copy2(args[args.index('--notes-file') + 1], os.environ['TEST_STABLE_NOTES'])
else:
    raise SystemExit(2)
''')
        gh.chmod(0o755)
        captured = self.root / 'stable.md'
        created = self.root / 'created.txt'
        env = {**self.env, 'RELEASE_REF': 'refs/heads/main', 'CANDIDATE_TAG': 'v0.7.0-rc.1',
               'TEST_CANDIDATE': str(candidate_file), 'TEST_ASSETS': str(assets),
               'TEST_CREATED': str(created), 'TEST_STABLE_NOTES': str(captured)}
        promote = SCRIPT.parent / 'promote-release.sh'
        result = subprocess.run(['/bin/bash', str(promote)], cwd=self.repo, env=env,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(candidate_sha, created.read_text())
        self.assertIn('Edited by the maintainer', captured.read_text())
        self.assertNotIn('This is not a stable release.', captured.read_text())

        created.unlink()
        (assets / names[0]).write_text('modified installer')
        result = subprocess.run(['/bin/bash', str(promote)], cwd=self.repo, env=env,
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(created.exists(), 'promotion must stop when checksums do not match')


if __name__ == '__main__':
    unittest.main()
