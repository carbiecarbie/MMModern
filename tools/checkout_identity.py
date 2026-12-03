"""Identify the Git snapshot and the bytes a native compiler actually sees."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile

REPO = Path(__file__).resolve().parents[1]


def digest(path):
    with path.open('rb') as stream:
        result = hashlib.sha256()
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(chunk)
    return result.hexdigest()


def snapshot(root=REPO, git_dir=None, patch=None):
    root = Path(root).resolve(strict=True)
    # Always address this checkout, even when invoked from a Git hook or WSL
    # with a translated Windows linked-worktree gitdir.
    location_keys = {'GIT_DIR', 'GIT_COMMON_DIR', 'GIT_WORK_TREE', 'GIT_INDEX_FILE',
                     'GIT_OBJECT_DIRECTORY', 'GIT_ALTERNATE_OBJECT_DIRECTORIES'}
    env = {k: v for k, v in os.environ.items() if k not in location_keys}
    if git_dir:
        env.update(GIT_DIR=str(git_dir), GIT_WORK_TREE=str(root))

    def git(*args):
        return subprocess.check_output(['git', '-C', str(root), *args], env=env)

    head = git('rev-parse', '--verify', 'HEAD').decode('ascii').strip()
    objects = os.fsdecode(git('rev-parse', '--path-format=absolute', '--git-path', 'objects').rstrip(b'\r\n'))
    with tempfile.TemporaryDirectory(prefix='mmodern-index-') as tmp:
        odb = Path(tmp, 'objects')
        odb.mkdir()
        env.update(GIT_INDEX_FILE=str(Path(tmp, 'index')), GIT_OBJECT_DIRECTORY=str(odb),
                   GIT_ALTERNATE_OBJECT_DIRECTORIES=objects)
        git('read-tree', head)
        git('-c', 'core.safecrlf=false', 'add', '-A', '--', '.', ':(exclude).claude')
        diff = git('diff', '--cached', '--binary', '--full-index', '--no-color', '--no-ext-diff', head)
        if patch is not None:
            Path(patch).write_bytes(diff)
        raw, local = hashlib.sha256(), hashlib.sha256()
        for entry in git('ls-files', '--stage', '-z', '--', '.', ':(exclude).claude').split(b'\0'):
            if not entry:
                continue
            metadata, name = entry.split(b'\t', 1)
            mode = metadata.split(b' ', 1)[0]
            path = root / os.fsdecode(name)
            info = path.lstat()
            if mode == b'120000' and stat.S_ISLNK(info.st_mode):
                contents = hashlib.sha256(os.fsencode(os.readlink(path))).hexdigest()
            elif mode in (b'100644', b'100755') and stat.S_ISREG(info.st_mode):
                contents = digest(path)
            else:
                raise ValueError(f'Unsupported working-tree entry: {path}')
            raw.update(mode + b'\0' + name + b'\0' + bytes.fromhex(contents))
            # A same-byte edit/revert during a run still changes local metadata.
            local.update(name + b'\0' + repr((info.st_mode, info.st_ino, info.st_mtime_ns,
                                              info.st_ctime_ns)).encode() + b'\0')
        if git('rev-parse', 'HEAD').decode('ascii').strip() != head:
            raise ValueError('HEAD changed while reading the checkout')
    return dict(head=head, diff_sha256=hashlib.sha256(diff).hexdigest(),
                worktree_sha256=raw.hexdigest(), local_stat_sha256=local.hexdigest())


def build_cache(build, root=REPO):
    build = Path(build).resolve(strict=True)
    cache = build / 'CMakeCache.txt'
    values = dict(re.findall(r'^([\w]+):\w+=(.*)$', cache.read_text(encoding='utf-8'), re.M))
    for key, expected in [('CMAKE_HOME_DIRECTORY', root), ('CMAKE_CACHEFILE_DIR', build)]:
        if not Path(values[key]).samefile(expected):
            raise ValueError(f'{key} does not match the requested checkout/build')
    if values.get('MMODERN_ORIGINAL_DATA_TESTS') != 'ON' or not (build / 'CTestTestfile.cmake').is_file():
        raise ValueError('The complete validation requires MMODERN_ORIGINAL_DATA_TESTS=ON and CTest')
    flags = values.get('CMAKE_CXX_FLAGS_RELWITHDEBINFO', '').split()
    if (values.get('CMAKE_GENERATOR') != 'Ninja' or values.get('CMAKE_BUILD_TYPE') != 'RelWithDebInfo'
            or '-O2' not in flags or '-g' not in flags or
            b'-DNDEBUG' in (build / 'build.ninja').read_bytes()):
        raise ValueError('Expected Ninja RelWithDebInfo with -O2 -g and assertions')
    return values


def verify_ctest_log(build, log, ctest, configuration=''):
    args = [ctest, '--test-dir', str(build), '--show-only=json-v1']
    if configuration:
        args.extend(['--build-config', configuration])
    inventory = json.loads(subprocess.check_output(args))
    names = [test['name'] for test in inventory['tests']]
    count = len(names)

    raw = Path(log).read_bytes()
    encoding = 'utf-16' if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else 'utf-8-sig'
    lines = raw.decode(encoding, errors='replace').splitlines()
    summaries = [line.strip() for line in lines if re.match(r'\s*\d+% tests passed\b', line)]
    if not count or len(summaries) != 1 or not re.fullmatch(
            rf'100% tests passed(?:, 0 tests failed)? out of {count}', summaries[0]):
        raise ValueError('CTest summary does not match the complete registered suite')

    # Progress follows completion order, while the test number is the position
    # in the registered inventory. A successful summary alone can hide missing
    # or skipped tests.
    seen = set()
    result_row = re.compile(r'\s*(\d+)/(\d+)\s+Test\s+#\s*(\d+): (.*)')
    for line in lines:
        match = result_row.fullmatch(line)
        if not match:
            continue
        progress, total, number = map(int, match.groups()[:3])
        if progress != len(seen) + 1 or total != count or not 1 <= number <= count or number in seen:
            raise ValueError(f'Unexpected CTest progress or test number: {line.strip()}')
        name = re.escape(names[number - 1])
        if not re.fullmatch(rf'{name} \.+\s+Passed\s+\d+(?:\.\d+)? sec\s*', match[4]):
            raise ValueError(f'CTest test #{number} did not pass with its registered name: {line.strip()}')
        seen.add(number)
    if len(seen) != count:
        raise ValueError(f'CTest logged {len(seen)} of {count} registered results')


def portable(identity):
    return {key: identity[key] for key in ('head', 'diff_sha256', 'worktree_sha256')}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=REPO)
    parser.add_argument('--git-dir', type=Path)
    parser.add_argument('--patch', type=Path, help='write the binary Git patch for disposable clone sync')
    parser.add_argument('--build-dir', type=Path, help='also verify this checkout owns the complete build')
    parser.add_argument('--format', choices=['json', 'legacy', 'shell'], default='json')
    parser.add_argument('--ctest', default='ctest', help='CTest executable for checking the inventory')
    parser.add_argument('--configuration', default='', help='CTest build configuration used in the run')
    parser.add_argument('--check-log', type=Path, help='verify a successful full CTest log against the build inventory')
    args = parser.parse_args()
    if args.build_dir:
        build_cache(args.build_dir, args.root)
    if args.check_log:
        if not args.build_dir:
            parser.error('--check-log requires --build-dir')
        verify_ctest_log(args.build_dir, args.check_log, args.ctest, args.configuration)
        return
    result = snapshot(args.root, args.git_dir, args.patch)
    if args.format == 'legacy':
        print(result['head'], result['diff_sha256'], sep='\n')
    elif args.format == 'shell':
        print(*result.values())
    else:
        print(json.dumps(result, sort_keys=True))


if __name__ == '__main__':
    main()
