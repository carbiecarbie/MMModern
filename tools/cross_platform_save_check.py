"""M113 save equivalence on native Windows and Linux. Keep all evidence private."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import uuid

from checkout_identity import REPO, build_cache, digest, portable, snapshot
from m44_digest_audit import SCENARIOS, clean_environment, expected_digests, read_dump, write_json

PRESETS = ('m78-playtest',)
DUMP_ONLY_PRESETS = ('m103-enter-vertigo', 'm103-dragon-cave', 'm103-dwarf-mine',
                     'ellinger-speech', 'm101-castleview', 'm102-playtest', 'm103-fall')
EXPECTED_REFUSAL = ('witness exit 3: Presentation update failed: M44 exact restart before input | '
                    'Gameplay startup failed: M43 witnessed actions did not complete')
SCENARIO = {name: (seed, file) for name, _, seed, file in SCENARIOS}
LABELS = (*SCENARIO, *PRESETS, *DUMP_ONLY_PRESETS)
TARGETS = ('mmodern_save_dump', 'mmodern_m44_baseline_witness', 'mmodern_m43_cli_witness',
           'mmodern_m44_baseline_restart', 'mmodern_test_save')
PLATFORMS = {'linux', 'windows'}
TIMEOUT = 300


def require(condition, message):
    if not condition:
        raise ValueError(message)


def normalized_dump(path):
    return path.read_bytes().replace(b'\r\n', b'\n')


def refusal(text):
    lines = [re.sub(r'\s*\[[^\]]*\]', '', line).strip() for line in text.splitlines()
             if re.search(r'fail|error|exception|abort|assert|terminate', line, re.I)]
    return ' | '.join(lines) or '(no failure line)'


class Native:
    def __init__(self, build, game, out, toolchain=None):
        require(sys.platform in ('win32', 'linux'), 'Use native Windows or Linux')
        self.name = 'windows' if os.name == 'nt' else 'linux'
        self.build = build.resolve(strict=True)
        self.cache = build_cache(self.build)
        self.game = game.resolve(strict=True)
        self.out = out.resolve()
        require(self.build in self.out.parents, 'Evidence must be a new directory inside this build')
        self.out.mkdir(parents=True, exist_ok=False)
        self.toolchain = toolchain or str(Path(self.cache['CMAKE_CXX_COMPILER']).parent)

    def exe(self, name):
        return self.build / (name + ('.exe' if self.name == 'windows' else ''))

    def hashes(self):
        return {name: digest(self.exe(name)) for name in TARGETS}

    def run(self, args, log, extra=None):
        # Each invocation has its own player state and working directory. The
        # temporary preset destination is outside the source and installation.
        state = log.parent / (log.stem + '-home')
        state.mkdir()
        if self.name == 'windows':
            env = clean_environment(self.build)
            env['PATH'] = self.toolchain + os.pathsep + env['PATH']
            env['LOCALAPPDATA'] = str(state)
        else:
            env = dict(PATH=os.defpath, HOME=str(state), XDG_DATA_HOME=str(state),
                       SDL_VIDEODRIVER='dummy', SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy')
        env.update(MMODERN_PLAYER_DIR=str(state), MMODERN_SETTINGS_FILE=str(state / 'settings.ini'))
        env.update(extra or {})
        with log.open('xb') as stream:
            return subprocess.run(list(map(str, args)), env=env, cwd=log.parent, stdout=stream,
                                  stderr=subprocess.STDOUT, timeout=TIMEOUT).returncode


def generate_save(side, label, folder):
    folder.mkdir()
    if label in SCENARIO:
        seed, name = SCENARIO[label]
        target = TARGETS[2] if label == 'temple' else TARGETS[1]
        extra = {'MMODERN_M49_TRACE': str(folder / 'trace.txt')}
        if label != 'temple':
            extra['MMODERN_M44_SCENARIO'] = label
        code = side.run([side.exe(target), '--wall-clock', '0', '--journey-region', '--combat-seed', seed,
                         side.game, '--save-file', folder / name], folder / 'generate.log', extra)
        require(code == 0, f'{label}: generation failed ({code})')
        return folder / (name if label == 'temple' else name + '-final.mmsave')
    with tempfile.TemporaryDirectory(prefix='mmodern-xplat-') as tmp:
        save = Path(tmp) / 'preset.mmsave'
        code = side.run([side.exe(TARGETS[4]), label, side.game, save], folder / 'generate.log')
        require(code == 0, f'{label}: preset failed ({code})')
        return Path(shutil.copyfile(save, folder / 'preset.mmsave'))


def observe(side, label, folder):
    save = folder / 'save.mmsave'
    require(side.run([side.exe(TARGETS[0]), save], folder / 'dump.tsv') == 0, f'{label}: dump failed')
    scenario = label if label in ('mainland', 'services', 'roundtrip') else 'mainland'
    code = side.run([side.exe(TARGETS[3]), side.exe(TARGETS[1]), side.game, scenario, save],
                    folder / 'restart.log')
    (folder / 'restart.exit').write_text(str(code), encoding='ascii')


def case_result(folder, label, phase):
    save = folder / 'save.mmsave'
    data = save.read_bytes()
    fields = read_dump(folder / 'dump.tsv')
    require(int(fields['envelope.total_bytes']) == len(data) > 0, f'{label}: dump size differs')
    version = [int(fields[k]) for k in ('envelope.version', 'snapshot.journey.value.schema',
                                        'snapshot.journey.value.content')]
    resources = {p: int(fields['snapshot.resources.' + p]) for p in
                 ('clouds.size', 'clouds.crc32', 'darkside.value.size', 'darkside.value.crc32')}
    wrapper = (folder / 'restart.log').read_text(encoding='utf-8', errors='replace')
    code = int((folder / 'restart.exit').read_text(encoding='ascii'))
    children = list(folder.glob('m44-restart-*/restart.log'))
    require(len(children) == 1, f'{label}: missing or ambiguous witness log')
    child = children[0].read_text(encoding='utf-8', errors='replace')
    exits = re.findall(r'^PID \d+ exit (-?\d+)\b', wrapper, re.M)
    if label in DUMP_ONLY_PRESETS:
        outcome = 'witness exit 3: ' + refusal(child)
        require(code == 1 and exits == ['3'] and outcome == EXPECTED_REFUSAL, f'{label}: unexpected refusal')
    else:
        outcome = 'exact'
        require(code == 0 and exits == ['0'] and 'Baseline restart and final bytes exact' in wrapper and
                'M44 RESTORE EXACT BEFORE INPUT' in child and
                children[0].with_name('restart.mmsave').read_bytes() == data, f'{label}: F9 re-save differs')
    if phase == 'generate':
        for attempt in ('first', 'repeat'):
            if label in SCENARIO:
                name = SCENARIO[label][1] + ('' if label == 'temple' else '-final.mmsave')
                require((folder / attempt / 'trace.txt').stat().st_size > 0, f'{label}: missing trace')
            else:
                name = 'preset.mmsave'
            require((folder / attempt / 'generate.log').stat().st_size > 0 and
                    (folder / attempt / name).read_bytes() == data, f'{label}: generation differs')
    return dict(seed=SCENARIO[label][0] if label in SCENARIO else None,
                preset=label if label not in SCENARIO else None, size=len(data),
                sha256=hashlib.sha256(data).hexdigest(), format=version, resources=resources,
                dump_sha256=hashlib.sha256(normalized_dump(folder / 'dump.tsv')).hexdigest(), restart=outcome)


def ordinary_entry(path):
    info = path.lstat()
    return not stat.S_ISLNK(info.st_mode) and not (
        getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def inventory(folder):
    result = {}
    require(ordinary_entry(folder), 'Linked evidence directory')
    pending = [folder]
    while pending:
        for path in pending.pop().iterdir():
            require(ordinary_entry(path), f'Linked entry in evidence: {path}')
            if path.is_dir():
                pending.append(path)
            elif path != folder / 'manifest.json':
                require(path.is_file(), f'Unexpected evidence entry: {path}')
                result[path.relative_to(folder).as_posix()] = digest(path)
    return result


def cases(folder, phase):
    require({p.name for p in (folder / 'cases').iterdir()} == set(LABELS), 'Incomplete or extra scenarios')
    result = {name: case_result(folder / 'cases' / name, name, phase) for name in LABELS}
    for case in result.values():
        require(case['resources'] == result['temple']['resources'] and case['format'] == [26, 9, 14],
                'Inconsistent source data or save format')
    for name, expected in expected_digests().items():
        if expected:
            require(result[name]['sha256'] == expected, f'{name}: differs from recorded baseline')
    return result


def valid_hash(value, length=64):
    return isinstance(value, str) and bool(re.fullmatch('[a-f0-9]{' + str(length) + '}', value))


def read_manifest(folder, receipt, phase):
    path = folder / 'manifest.json'
    require(ordinary_entry(folder) and ordinary_entry(path) and valid_hash(receipt) and digest(path) == receipt, 'Manifest receipt differs')
    manifest = json.loads(path.read_text(encoding='utf-8'))
    require(manifest['schema'] == 1 and manifest['phase'] == phase and manifest['platform'] in PLATFORMS,
            'Wrong manifest phase, schema or platform')
    identity = manifest['snapshot']
    require(set(identity) == {'head', 'diff_sha256', 'worktree_sha256'} and valid_hash(identity['head'], 40)
            and valid_hash(identity['diff_sha256']) and valid_hash(identity['worktree_sha256']),
            'Invalid code identity')
    require(set(manifest['executables']) == set(TARGETS) and all(map(valid_hash, manifest['executables'].values()))
            and valid_hash(manifest['cache_sha256']), 'Incomplete build identity')
    if phase == 'validate':
        require(valid_hash(manifest['foreign_manifest']), 'Missing foreign generation receipt')
    require(manifest['files'] == inventory(folder), 'Transferred files differ from inventory')
    require(manifest['cases'] == cases(folder, phase), 'Manifest observations differ from evidence')
    return manifest


def native_phase(args):
    side = Native(args.build, args.game, args.out, args.windows_toolchain_bin)
    start = snapshot()
    subprocess.run(['cmake', '--build', str(side.build), '--parallel', '4', '--target', *TARGETS], check=True)
    binaries = side.hashes()
    cache_sha = digest(side.build / 'CMakeCache.txt')
    require(build_cache(side.build) and snapshot() == start, 'Checkout changed during build')
    foreign = None
    if args.phase == 'validate':
        foreign = read_manifest(args.foreign, args.foreign_sha256, 'generate')
        require(foreign['platform'] != side.name and foreign['snapshot'] == portable(start),
                'Foreign generation must use the peer platform and identical code')
    for label in LABELS:
        folder = side.out / 'cases' / label
        folder.mkdir(parents=True)
        if foreign:
            origin = args.foreign / 'cases' / label
            shutil.copyfile(origin / 'save.mmsave', folder / 'save.mmsave')
            require(digest(folder / 'save.mmsave') == foreign['cases'][label]['sha256'], 'Transferred save changed')
        else:
            first = generate_save(side, label, folder / 'first')
            repeat = generate_save(side, label, folder / 'repeat')
            require(first.read_bytes() == repeat.read_bytes(), f'{label}: independent generations differ')
            shutil.copyfile(first, folder / 'save.mmsave')
        observe(side, label, folder)
        print(f'{args.phase} {label}', flush=True)
    observations = cases(side.out, args.phase)
    if foreign:
        require(observations == foreign['cases'], 'Foreign dumps, F9 re-saves or refusals differ')
    files = inventory(side.out)
    require(snapshot() == start and side.hashes() == binaries and digest(side.build / 'CMakeCache.txt') == cache_sha,
            'Checkout or build changed during audit')
    manifest = dict(schema=1, phase=args.phase, platform=side.name, snapshot=portable(start),
                    executables=binaries, cache_sha256=cache_sha, cases=observations, files=files)
    if foreign:
        manifest['foreign_manifest'] = args.foreign_sha256
    path = side.out / 'manifest.json'
    write_json(path, manifest)
    print(f'{args.phase} {side.name} manifest SHA-256 {digest(path)}  {path}', flush=True)
    return digest(path)


def compare(generations, validations, output):
    # Validation receipts come independently from the two native hosts. Each
    # pins the entire generation received from its peer.
    checked = {osname: read_manifest(path, receipt, 'validate') for osname, (path, receipt) in validations.items()}
    made = {}
    for name, peer in (('windows', 'linux'), ('linux', 'windows')):
        receipt = checked[peer]['foreign_manifest']
        made[name] = read_manifest(generations[name], receipt, 'generate')
        own, incoming = made[name], checked[name]
        require(own['platform'] == incoming['platform'] == name and
                all(own[key] == incoming[key] for key in ('executables', 'cache_sha256', 'snapshot')),
                f'{name}: validation used a different build')
    require(made['linux']['snapshot'] == made['windows']['snapshot'], 'Incompatible snapshots')
    for name, peer in (('windows', 'linux'), ('linux', 'windows')):
        require(made[name]['cases'] == checked[peer]['cases'] == made[peer]['cases'], 'Observations differ')
        for label in LABELS:
            p = Path('cases', label)
            own = generations[name] / p
            for other in (generations[peer] / p, validations[peer][0] / p):
                require((own / 'save.mmsave').read_bytes() == (other / 'save.mmsave').read_bytes() and
                        normalized_dump(own / 'dump.tsv') == normalized_dump(other / 'dump.tsv'),
                        f'{name}/{label}: save bytes or decoded fields differ')
    report = dict(schema=1, snapshot=made['linux']['snapshot'], cases=made['linux']['cases'], failures=0,
                  manifests={name: {'generate': digest(generations[name] / 'manifest.json'),
                                    'validate': validations[name][1]} for name in sorted(PLATFORMS)})
    with output.open('x', encoding='utf-8') as stream:
        json.dump(report, stream, indent=2)
    print(f'{2 * len(LABELS)} foreign saves verified. Report: {output}')


def legacy(argv):
    """Use the same phases with a Windows coordinator and native WSL executables."""
    parser = argparse.ArgumentParser(description=legacy.__doc__)
    parser.add_argument('--windows-build', type=Path, required=True)
    parser.add_argument('--game', type=Path, required=True)
    parser.add_argument('--linux-repo', required=True)
    parser.add_argument('--linux-build', default='build-linux-rel')
    parser.add_argument('--linux-game', required=True)
    parser.add_argument('--windows-toolchain-bin')
    a = parser.parse_args(argv)
    require(os.name == 'nt' and all(v.startswith('/') and ':' not in v for v in (a.linux_repo, a.linux_game)),
            'The WSL coordinator requires Windows and absolute WSL paths')
    base = a.windows_build.resolve() / 'xplat-save-check' / uuid.uuid4().hex
    base.mkdir(parents=True)
    wsl = ['wsl.exe', '--exec']
    shared = subprocess.check_output([*wsl, 'wslpath', '-u', str(base)], text=True).strip()
    build = a.linux_build if a.linux_build.startswith('/') else a.linux_repo + '/' + a.linux_build
    linux_out = build + '/xplat-save-check/' + base.name
    linux = [*wsl, 'python3', '-B', a.linux_repo + '/tools/cross_platform_save_check.py']
    win_args = ['--build', str(a.windows_build), '--game', str(a.game)]
    if a.windows_toolchain_bin:
        win_args.extend(['--windows-toolchain-bin', a.windows_toolchain_bin])
    lin_args = ['--build', build, '--game', a.linux_game]
    win = base / 'windows'
    wr = main(['generate', *win_args, '--out', str(win)])
    subprocess.run([*linux, 'generate', *lin_args, '--out', linux_out + '/linux'], check=True)
    subprocess.run([*wsl, 'cp', '-R', linux_out + '/linux', shared + '/linux'], check=True)
    lr = subprocess.check_output([*wsl, 'sha256sum', linux_out + '/linux/manifest.json'], text=True).split()[0]
    wv = main(['validate', *win_args, '--out', str(base / 'windows-read'), '--foreign', str(base / 'linux'),
               '--foreign-sha256', lr])
    subprocess.run([*linux, 'validate', *lin_args, '--out', linux_out + '/linux-read', '--foreign',
                    shared + '/windows', '--foreign-sha256', wr], check=True)
    subprocess.run([*wsl, 'cp', '-R', linux_out + '/linux-read', shared + '/linux-read'], check=True)
    lv = subprocess.check_output([*wsl, 'sha256sum', linux_out + '/linux-read/manifest.json'], text=True).split()[0]
    compare({'windows': win, 'linux': base / 'linux'},
            {'windows': (base / 'windows-read', wv), 'linux': (base / 'linux-read', lv)}, base / 'report.json')


def main(argv):
    if '--windows-build' in argv:
        return legacy(argv)
    parser = argparse.ArgumentParser(description=__doc__)
    phases = parser.add_subparsers(dest='phase', required=True)
    for phase in ('generate', 'validate'):
        p = phases.add_parser(phase)
        p.add_argument('--build', type=Path, required=True)
        p.add_argument('--game', type=Path, required=True)
        p.add_argument('--out', type=Path, required=True)
        p.add_argument('--windows-toolchain-bin')
        if phase == 'validate':
            p.add_argument('--foreign', type=Path, required=True)
            p.add_argument('--foreign-sha256', required=True)
    p = phases.add_parser('compare')
    for name in sorted(PLATFORMS):
        p.add_argument('--' + name, type=Path, required=True)
        p.add_argument('--' + name + '-read', type=Path, required=True)
        p.add_argument('--' + name + '-receipt', required=True)
    p.add_argument('--report', type=Path, required=True)
    args = parser.parse_args(argv)
    if args.phase == 'compare':
        return compare({'windows': args.windows, 'linux': args.linux},
                       {'windows': (args.windows_read, args.windows_receipt),
                        'linux': (args.linux_read, args.linux_receipt)}, args.report)
    return native_phase(args)


if __name__ == '__main__':
    try:
        main(sys.argv[1:])
    except (KeyError, ValueError, OSError, subprocess.SubprocessError) as exc:
        sys.exit(f'M113 check failed: {exc}')
