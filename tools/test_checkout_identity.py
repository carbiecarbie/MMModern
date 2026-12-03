"""Native runner regressions in private disposable clones, without game data."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

from checkout_identity import REPO, digest, portable, snapshot, verify_ctest_log


class CTestLogTests(unittest.TestCase):
    passed = (
        '1/2 Test #2: beta with spaces ...   Passed    0.06 sec\n',
        '2/2 Test #1: alpha ..............   Passed    0.03 sec\n',
    )
    summary = '100% tests passed out of 2\n'
    legacy_summary = '100% tests passed, 0 tests failed out of 2\n'

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.build = Path(temp.name)
        self.log = self.build / 'full.log'
        cmake = Path(shutil.which('cmake')).as_posix()
        (self.build / 'CTestTestfile.cmake').write_text(
            f'add_test("alpha" "{cmake}" -E true)\n'
            f'add_test("beta with spaces" "{cmake}" -E true)\n', encoding='utf-8')

    def verify(self, text, encoding='utf-8'):
        self.log.write_bytes(text.encode(encoding))
        verify_ctest_log(self.build, self.log, 'ctest')

    def test_accepts_both_success_summaries(self):
        rows = ''.join(self.passed)
        self.verify(rows + self.legacy_summary)
        self.verify((rows + self.summary).replace('\n', '\r\n'), 'utf-8')
        self.verify((rows + self.summary).replace('\n', '\r\n'), 'utf-16')

    def test_rejects_incomplete_or_inconsistent_results(self):
        first, last = self.passed
        cases = {
            'truncated': first + self.legacy_summary,
            'duplicate test': first + first.replace('1/2', '2/2') + self.legacy_summary,
            'wrong name': first + last.replace('alpha', 'other') + self.legacy_summary,
            'wrong id': first + last.replace('#1', '#3') + self.legacy_summary,
            'wrong total': first + last.replace('2/2', '2/3') + self.legacy_summary,
            'repeated ordinal': first + last.replace('2/2', '1/2') + self.legacy_summary,
            'skipped': first + last.replace('Passed', '***Skipped') + self.legacy_summary,
            'failed': first + last.replace('Passed', '***Failed') + self.legacy_summary,
            'wrong summary total': first + last + self.legacy_summary.replace('of 2', 'of 1'),
            'conflicting summaries': first + last + '50% tests passed, 1 tests failed out of 2\n' + self.legacy_summary,
        }
        for reason, log in cases.items():
            with self.subTest(reason=reason), self.assertRaises(ValueError):
                self.verify(log)


class IdentityTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.base = Path(self.tmp.name)
        self.repo = self.base / 'source with spaces'
        subprocess.run(['git', 'clone', '-q', '--no-hardlinks', str(REPO), str(self.repo)], check=True)
        for name in ('checkout_identity.py', 'run-full-ctest.sh'):
            shutil.copyfile(REPO / 'tools' / name, self.repo / 'tools' / name)
        self.build = self.repo / 'build-test'

    def runner(self, *args, **env):
        return subprocess.run(['bash', str(self.repo / 'tools/run-full-ctest.sh'), *map(str, args)],
                              env={**os.environ, **env}, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True)

    def test_index_exclusions_untracked_bytes_and_filters(self):
        index = self.repo / '.git/index'
        (self.repo / 'staged.txt').write_text('pending\n')
        subprocess.run(['git', '-C', str(self.repo), 'add', 'staged.txt'], check=True)
        before = digest(index)
        identity = snapshot(self.repo)
        excluded = self.repo / '.claude'
        excluded.mkdir(exist_ok=True)
        (excluded / 'local').write_bytes(b'private')
        self.assertEqual(identity, snapshot(self.repo))
        new = self.repo / 'untracked.md'
        new.write_bytes(b'one\n')
        lf = snapshot(self.repo)
        new.write_bytes(b'one\r\n')
        crlf = snapshot(self.repo)
        self.assertEqual(lf['diff_sha256'], crlf['diff_sha256'])
        self.assertNotEqual(lf['worktree_sha256'], crlf['worktree_sha256'])
        self.assertNotEqual(lf['diff_sha256'], identity['diff_sha256'])
        if os.name == 'posix':
            new.chmod(0o755)
            mode = snapshot(self.repo)
            self.assertNotEqual(mode['diff_sha256'], crlf['diff_sha256'])
        self.assertEqual(before, digest(index))

    @unittest.skipUnless(os.name == 'posix', 'Linux Bash executor')
    def test_legacy_fingerprint_and_linked_metadata(self):
        old = subprocess.check_output(['git', '-C', str(self.repo), 'show',
                                      '0b47f6a2:tools/run-full-ctest.sh'])
        # Use the legacy script at a path underneath the same source.
        self.build.mkdir()
        old_path = self.build / 'legacy.sh'
        old_path.write_bytes(old)
        expected = subprocess.check_output(['bash', old_path, '--fingerprint'], text=True)
        self.assertEqual(self.runner('--fingerprint').stdout, expected)
        old_git = self.base / 'metadata'
        (self.repo / '.git').rename(old_git)
        (self.repo / '.git').write_text(f'gitdir: {old_git}\n')
        self.assertEqual(self.runner('--fingerprint').stdout, expected)

    def configure(self, folder, data='ON', mutation=''):
        build = folder / 'build-test'
        (folder / 'CMakeLists.txt').write_text(
            'cmake_minimum_required(VERSION 3.20)\nproject(validation NONE)\n'
            'enable_testing()\noption(MMODERN_ORIGINAL_DATA_TESTS "Complete" ON)\n'
            'add_test(NAME witness COMMAND "${CMAKE_COMMAND}" -E true)\n'
            'add_custom_target(update ALL COMMAND "${CMAKE_COMMAND}" -E touch '
            '"${CMAKE_BINARY_DIR}/mmodern"' + mutation + ')\n')
        subprocess.run(['cmake', '-S', folder, '-B', build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=RelWithDebInfo',
                        '-DCMAKE_CXX_FLAGS_RELWITHDEBINFO=-O2 -g',
                        '-DMMODERN_ORIGINAL_DATA_TESTS=' + data], check=True, stdout=subprocess.DEVNULL)
        return build

    @unittest.skipUnless(os.name == 'posix' and getattr(os, 'getuid', lambda: 0)() != 0, 'Unprivileged Linux runner')
    def test_native_rebuild_and_mutation_rejection(self):
        self.configure(self.repo)
        result = self.runner('--build-dir', self.build)
        self.assertEqual(result.returncode, 0, result.stdout)
        self.assertTrue((self.build / 'mmodern').is_file())
        other = self.base / 'mutating-ctest'
        other.write_text('#!/bin/sh\nprintf dirty >> "$CHANGED"\necho "test finished"\n')
        other.chmod(0o700)
        changed = self.runner('--build-dir', self.build, '--ctest', other, CHANGED=str(self.repo / 'AGENTS.md'))
        self.assertNotEqual(changed.returncode, 0)
        summaries = [p.read_text() for p in self.build.glob('ctest-results/*/summary.txt')]
        self.assertTrue(any('Checkout changed during validation' in s for s in summaries))
        other.write_text('#!/bin/sh\necho "one test finished"\n')
        short = self.runner('--build-dir', self.build, '--ctest', other)
        self.assertNotEqual(short.returncode, 0)
        self.configure(self.repo, mutation=' COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_SOURCE_DIR}/new.cpp"')
        self.assertNotEqual(self.runner('--build-dir', self.build).returncode, 0)
        self.assertTrue(any('Checkout changed during build' in p.with_name('full.log').read_text()
                            for p in self.build.glob('ctest-results/*/summary.txt')))

    @unittest.skipUnless(os.name == 'posix' and getattr(os, 'getuid', lambda: 0)() != 0, 'Unprivileged Linux runner')
    def test_sync_guard_sync_only_and_wrong_build(self):
        other = self.base / 'disposable'
        subprocess.run(['git', 'clone', '-q', '--no-hardlinks', self.repo, other], check=True)
        self.configure(self.repo)
        foreign = self.configure(other)
        marker = other / 'keep-until-designated'
        marker.touch()
        self.assertNotEqual(self.runner('--build-dir', foreign).returncode, 0)
        args = ('--build-dir', foreign, '--sync-from', self.repo, '--sync-only')
        self.assertNotEqual(self.runner(*args, MMODERN_WSL_VALIDATION_CLONE=str(self.repo)).returncode, 0)
        self.assertTrue(marker.is_file())
        sync = self.runner(*args, MMODERN_WSL_VALIDATION_CLONE=str(other))
        self.assertEqual(sync.returncode, 0, sync.stdout)
        self.assertFalse((foreign / 'mmodern').exists())
        self.assertEqual(portable(snapshot(other)), portable(snapshot(self.repo)))
        self.configure(self.repo, data='OFF')
        self.assertNotEqual(self.runner('--build-dir', self.build).returncode, 0)
