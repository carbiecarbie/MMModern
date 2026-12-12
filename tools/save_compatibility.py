"""Offline save compatibility audit. Use only private, disposable directories.

After checking each release archive and recording the producer's own Load,
supply origins.json and TAG/{original,observed}.mmsave. Keep the digest of
origins.json independently. On each native build run history and generate,
then transfer the peer's generation and run read. Keep the six printed
manifest receipts outside the transferred directories. Compare on either
build with all six pairs of directory and receipt, in any order.
"""
import argparse
import hashlib
from itertools import zip_longest
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

from checkout_identity import build_cache, digest, portable, snapshot
from cross_platform_save_check import inventory, ordinary_entry, require, valid_hash

CURRENT = ('ellinger', 'mixed', 'inn', 'clouds', 'darkside', 'world')
TAGS = dict(zip(('v0.16.0', 'v0.17.0', 'v0.18.0', 'v0.19.0', 'v0.20.0', 'v0.20.1'),
                ('5701a95c7424', 'be8837e1a41f', '1687c4f35406', 'c83ff6d2e281', 'ea83935d0fe8', 'd53ab01445fb')))
PLATFORMS = ('linux', 'windows')
PHASES = ('history', 'generate', 'read')
TARGETS = ('mmodern_save_compatibility', 'mmodern_save_dump')
TIME = 'snapshot.journey.value.playTimeSeconds'
CRC = 'envelope.crc32'


def load(path, receipt):
    require(ordinary_entry(path) and digest(path) == receipt, f'{path}: wrong receipt')
    return json.loads(path.read_text(encoding='utf-8'))


def origins(folder, receipt):
    records = load(folder / 'origins.json', receipt)
    require(set(records) == set(TAGS), 'Missing or unexpected release')
    require(len({item['original'] for item in records.values()}) == len(TAGS), 'Duplicate release bytes')
    names = []
    for tag, item in records.items():
        require(item['tag'] == tag and valid_hash(item['commit'], 40) and
                item['commit'].startswith(TAGS[tag]) and all(valid_hash(item[k]) for k in ('zip', 'exe')) and
                item['host'] and item['language'] in ('english', 'russian') and item['action'] == 'Right' and
                item['location'] == [0, 28, 17, 4, 0], f'{tag}: invalid origin')
        name = bytes.fromhex(item['name'])
        require(name and (name.isascii() if item['language'] == 'english' else
                any('А' <= c <= 'я' for c in name.decode('cp866'))), f'{tag}: wrong language or name')
        names.append(name)
        for stem in ('original', 'observed'):
            require(digest(folder / tag / (stem + '.mmsave')) == item[stem], f'{tag}: changed {stem}')
    require(any(n.isascii() for n in names) and any(not n.isascii() for n in names), 'Missing CP866 or English name')
    return records


def fields(dump, path):
    data = subprocess.check_output([dump, path], timeout=60).decode('ascii').splitlines()
    values = dict(line.split('\t') for line in data)
    require(len(values) == len(data) and [int(values[k]) for k in
            ('envelope.version', 'snapshot.journey.value.schema', 'snapshot.journey.value.content')] == [26, 9, 14],
            f'{path}: invalid dump')
    return values


def same(a, b, step):
    for k in sorted(a.keys() | b.keys()):
        if k != CRC and a.get(k) != b.get(k):
            raise ValueError(f'{step}: {k} expected {a.get(k)}, got {b.get(k)}')
    require(a.get(CRC) == b.get(CRC), f'{step}: CRC differs')


def historical_check(tag, origin, source, observed, action):
    signature = [int(source['snapshot.resources.' + k]) for k in
                 ('clouds.size', 'clouds.crc32', 'darkside.value.size', 'darkside.value.crc32')]
    require(signature == origin['archives'] and source['snapshot.name.value'] == 'hex:' + origin['name'],
            f'{tag}: wrong archives or name')
    camera = [int(observed['snapshot.camera.' + k]) for k in ('mapId.side', 'mapId.number', 'x', 'y', 'direction')]
    require(camera == origin['location'], f'{tag}: wrong observed action')
    # The producer used the real clock and opened Map before saving. Validate
    # the specific elapsed interval. The controlled action has not saved yet.
    require(int(observed[TIME]) - int(source[TIME]) == origin['elapsed'] >= 0 and action[TIME] == source[TIME],
            f'{tag}: unexpected play time')
    same({**action, TIME: observed[TIME], CRC: observed[CRC]}, observed, tag + '/Right')


def identities(build):
    build_cache(build)
    suffix = '.exe' if os.name == 'nt' else ''
    return {name: digest(build / (name + suffix)) for name in TARGETS} | {'cache': digest(build / 'CMakeCache.txt')}


def stages(label, phase):
    if phase == 'generate':
        yield 'produce', ['before', 'checkpoint'] + (['continuous'] if label in ('ellinger', 'mixed') else [])
    yield 'read', (['exit'] if label == 'inn' else ['frame', 'entry']) + ['action', 'saved']
    yield 'resume', ['frame', 'entry', 'action']


def same_save(dump, left, right, context):
    if left.read_bytes() != right.read_bytes():
        same(fields(dump, left), fields(dump, right), context)
        raise ValueError(context + ': different wire bytes')


def same_trace(left, right, context):
    for n, (x, y) in enumerate(zip_longest(left, right), 1):
        require(x == y, f'{context} trace line {n}: expected {x}, got {y}')


def compare_step(dump, left, right, label, step, names, context):
    x, _, a = left
    y, _, b = right
    for name in names:
        path = Path('cases') / label / step / (name + '.mmsave')
        same_save(dump, x / path, y / path, f'{context}/{step}/{name}')
    same_trace(a['cases'][label][step]['trace'], b['cases'][label][step]['trace'], f'{context}/{step}')


def inspect(case, label, phase, dump):
    results = {}
    for step, names in stages(label, phase):
        folder = case / step
        trace = (folder / 'actions.txt').read_text(encoding='ascii').splitlines()
        first = trace[0].split()
        source = folder / 'before.mmsave' if step == 'produce' else (
            case / 'read/saved.mmsave' if step == 'resume' else case / 'source.mmsave')
        require(first[1:] == ['history' if label in TAGS else label, step, digest(source)] and
                trace.count('raw ' + digest(source)) == 1 and any(t.startswith('input ') for t in trace),
                f'{label}/{step}: wrong restart')
        results[step] = {'trace': trace}
        for name in names:
            file = folder / (name + '.mmsave')
            decoded = fields(dump, file)
            results[step][name] = [digest(file), hashlib.sha256(json.dumps(decoded, sort_keys=True).encode()).hexdigest()]
    if phase == 'generate':
        require(digest(case / 'source.mmsave') == results['produce']['checkpoint'][0], 'Checkpoint changed')
        if label in ('ellinger', 'mixed'):
            same_save(dump, case / 'produce/continuous.mmsave', case / 'read/action.mmsave',
                      f'{label}/first action after restart')
    if phase == 'generate' and label in ('clouds', 'darkside', 'world', 'inn'):
        require(results['produce']['before'][0] != results['produce']['checkpoint'][0], 'Missing forced write')
    return results


def verify(folder, receipt, dump):
    m = load(folder / 'manifest.json', receipt)
    require(m['platform'] in PLATFORMS and m['phase'] in PHASES and m['version'] == 1, 'Invalid manifest')
    require(m['files'] == inventory(folder), f'{folder}: changed files')
    require(set(m['build']) == {*TARGETS, 'cache'} and all(map(valid_hash, m['build'].values())), 'Build identity')
    labels = TAGS if m['phase'] == 'history' else CURRENT
    require({p.name for p in (folder / 'cases').iterdir()} == set(labels), 'Wrong case inventory')
    require(m['cases'] == {k: inspect(folder / 'cases' / k, k, m['phase'], dump) for k in labels},
            'Decoded evidence differs')
    return m


def run(args, dump):
    build, out = args.build.resolve(), args.out.resolve()
    platform = 'windows' if sys.platform == 'win32' else 'linux'
    require(sys.platform in ('linux', 'win32'), 'Use native Windows or Linux')
    start, binaries = snapshot(), identities(build)
    phase = args.phase
    if phase == 'history':
        releases = origins(args.source, args.receipt)
    elif phase == 'read':
        producer = verify(args.source, args.receipt, dump)
        require(producer['phase'] == 'generate' and producer['platform'] != platform and
                producer['snapshot'] == portable(start), 'Wrong peer source or platform')
    out.mkdir(mode=0o700, parents=True, exist_ok=False)
    cases = {}
    for label in TAGS if phase == 'history' else CURRENT:
        case = out / 'cases' / label
        case.mkdir(parents=True)
        source = case / 'source.mmsave'
        if phase != 'generate':
            path = (args.source / label / 'original.mmsave' if phase == 'history' else
                    args.source / 'cases' / label / source.name)
            shutil.copyfile(path, source)
            expected = (releases[label]['original'] if phase == 'history' else
                        producer['cases'][label]['produce']['checkpoint'][0])
            require(digest(source) == expected, f'{label}: wrong input bytes')
        for step, _ in stages(label, phase):
            src = source
            if step == 'produce':
                previous = {'darkside': 'clouds', 'world': 'darkside'}.get(label)
                src = case.parent / previous / 'read/action.mmsave' if previous else '-'
            elif step == 'resume':
                src = case / 'read/saved.mmsave'
            command = [dump.with_name(TARGETS[0] + dump.suffix), args.game.resolve(), dump,
                       'history' if phase == 'history' else label, step, src, case / step]
            env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_RENDER_DRIVER='software', SDL_AUDIODRIVER='dummy')
            with (case / (step + '.log')).open('xb') as log:
                subprocess.run(command, env=env, cwd=case, stdout=log, stderr=subprocess.STDOUT,
                               timeout=300, check=True)
            if step == 'produce':
                shutil.copyfile(case / 'produce/checkpoint.mmsave', source)
        if phase == 'history':
            historical_check(label, releases[label], fields(dump, source),
                             fields(dump, args.source / label / 'observed.mmsave'),
                             fields(dump, case / 'read/action.mmsave'))
        cases[label] = inspect(case, label, phase, dump)
        print(platform, phase, label, digest(source), flush=True)
    if phase == 'history':
        require(origins(args.source, args.receipt) == releases, 'Changed historical sources')
    if phase == 'read':
        require(verify(args.source, args.receipt, dump) == producer, 'Changed peer sources')
    require(snapshot() == start and binaries == identities(build), 'Build or checkout changed')
    manifest = dict(version=1, phase=phase, platform=platform, snapshot=portable(start), build=binaries,
                    source=args.receipt, files=inventory(out), cases=cases)
    target = out / 'manifest.json'
    target.write_text(json.dumps(manifest, indent=2, sort_keys=True), encoding='utf-8')
    print('receipt', digest(target))


def pairings(batches, identity, history):
    expected = {(host, phase) for host in PLATFORMS for phase in PHASES}
    require(set(batches) == expected, 'Both readers, both producers and both directions required')
    for host, peer in (PLATFORMS, PLATFORMS[::-1]):
        generation = batches[host, 'generate'][2]
        for phase in PHASES:
            _, _, m = batches[host, phase]
            require(m['snapshot'] == identity and m['build'] == generation['build'], 'Source or build differs')
            expected_source = {'history': history, 'generate': None, 'read': batches[peer, 'generate'][1]}[phase]
            require(m['source'] == expected_source, f'{host} {phase}: source receipt differs')


def compare(args, dump):
    start = snapshot()
    records = origins(args.source, args.receipt)
    batches = {}
    for folder, receipt in args.batch:
        root = Path(folder)
        m = verify(root, receipt, dump)
        key = m['platform'], m['phase']
        require(key not in batches, 'Duplicate platform and phase')
        batches[key] = (root, receipt, m)
    pairings(batches, portable(start), args.receipt)
    for label in CURRENT:
        step, names = next(stages(label, 'generate'))
        compare_step(dump, batches['linux', 'generate'], batches['windows', 'generate'],
                     label, step, names, f'native producers/{label}')
    for host, peer in (PLATFORMS, PLATFORMS[::-1]):
        for phase in ('history', 'generate'):
            left = batches[host, phase]
            right = batches[peer, 'history' if phase == 'history' else 'read']
            for label in left[2]['cases']:
                x, y = left[0] / 'cases' / label, right[0] / 'cases' / label
                context = f'{host}->{peer}/{label}'
                same_save(dump, x / 'source.mmsave', y / 'source.mmsave', context + '/input')
                if phase == 'history':
                    require(digest(x / 'source.mmsave') == records[label]['original'], context + ': changed origin')
                    historical_check(label, records[label], fields(dump, x / 'source.mmsave'),
                                     fields(dump, args.source / label / 'observed.mmsave'),
                                     fields(dump, x / 'read/action.mmsave'))
                    context = f'{label} on {host}'
                for step, names in stages(label, 'read'):
                    compare_step(dump, left, right, label, step, names, context)
                print(context, 'exact')
    require(snapshot() == start, 'Checkout changed during comparison')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('phase', choices=(*PHASES, 'compare'))
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--game', type=Path)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--receipt')
    parser.add_argument('--batch', nargs=2, action='append', metavar=('DIR', 'SHA256'))
    args = parser.parse_args()
    if args.phase != 'generate' and not (args.source and args.receipt):
        parser.error('provide --source and its independent --receipt')
    dump = args.build.resolve() / (TARGETS[1] + ('.exe' if os.name == 'nt' else ''))
    if args.phase == 'compare':
        require(len(args.batch or []) == 6, 'Expected six batches')
        compare(args, dump)
    else:
        require(args.game and args.out, 'Expected --game and --out')
        run(args, dump)


if __name__ == '__main__':
    main()
