"""Exercise transfer/consolidation with synthetic evidence and no game files."""
import hashlib
import json
from pathlib import Path
import shutil
import tempfile
import unittest
from unittest.mock import patch

import cross_platform_save_check as audit


class TransferTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        baseline = patch.object(audit, 'expected_digests', return_value={})
        baseline.start()
        self.addCleanup(baseline.stop)
        self.generations = {}
        self.validations = {}
        self.receipts = {}
        for name in sorted(audit.PLATFORMS):
            folder = self.root / name
            self.generations[name] = folder
            self.receipts[name] = self.bundle(folder, name, 'generate')
        for name, peer in (('linux', 'windows'), ('windows', 'linux')):
            folder = self.root / (name + '-read')
            self.validations[name] = (folder, self.bundle(folder, name, 'validate', self.receipts[peer]))
        self.report = self.root / 'report.json'

    def bundle(self, folder, platform, phase, receipt=None):
        for label in audit.LABELS:
            case = folder / 'cases' / label
            child = case / 'm44-restart-123'
            child.mkdir(parents=True)
            save = (label + '\r\n').encode() + b'\0\xff'
            refuse = label in audit.DUMP_ONLY_PRESETS
            (case / 'save.mmsave').write_bytes(save)
            if phase == 'generate':
                for attempt in ('first', 'repeat'):
                    dest = case / attempt
                    dest.mkdir()
                    out = 'preset.mmsave'
                    if label in audit.SCENARIO:
                        out = audit.SCENARIO[label][1] + ('' if label == 'temple' else '-final.mmsave')
                    (dest / out).write_bytes(save)
                    (dest / 'generate.log').write_text('generated')
                    if label in audit.SCENARIO:
                        (dest / 'trace.txt').write_text('trace')
            fields = {'envelope.total_bytes': len(save), 'envelope.version': 26,
                      'snapshot.journey.value.schema': 9, 'snapshot.journey.value.content': 14}
            fields.update({'snapshot.resources.' + key: val for key, val in zip(
                ('clouds.size', 'clouds.crc32', 'darkside.value.size', 'darkside.value.crc32'), (1, 2, 3, 4))})
            eol = b'\r\n' if platform == 'windows' else b'\n'
            (case / 'dump.tsv').write_bytes(b''.join(f'{k}\t{v}'.encode() + eol for k, v in fields.items()))
            (case / 'restart.exit').write_text('1' if refuse else '0')
            (case / 'restart.log').write_text('PID 123 exit 3 wait 0\n' if refuse else
                                              'PID 123 exit 0 wait 0\nBaseline restart and final bytes exact\n')
            (child / 'restart.log').write_text(audit.EXPECTED_REFUSAL.split(': ', 1)[1].replace(' | ', '\n')
                                               if refuse else 'M44 RESTORE EXACT BEFORE INPUT\n')
            (child / 'restart.mmsave').write_bytes(save)
        manifest = dict(schema=1, phase=phase, platform=platform,
                        snapshot=dict(head='0' * 40, diff_sha256='1' * 64, worktree_sha256='2' * 64),
                        executables={k: hashlib.sha256((platform + k).encode()).hexdigest() for k in audit.TARGETS},
                        cache_sha256='3' * 64, cases=audit.cases(folder, phase), files=audit.inventory(folder))
        if receipt:
            manifest['foreign_manifest'] = receipt
        return self.publish(folder, manifest)

    def publish(self, folder, manifest):
        path = folder / 'manifest.json'
        audit.write_json(path, manifest)
        return audit.digest(path)

    def compare(self):
        audit.compare(self.generations, self.validations, self.report)

    def test_relocated_bundles_and_crlf_dumps(self):
        moved = self.root / 'transferred Linux'
        shutil.copytree(self.generations['linux'], moved)
        self.generations['linux'] = moved
        self.compare()
        self.assertEqual(len(json.loads(self.report.read_text())['cases']), 12)

    def test_edited_bytes_or_missing_generation_log(self):
        path = self.generations['linux'] / 'cases/mainland/save.mmsave'
        old = path.read_bytes()
        path.write_bytes(old.replace(b'\r\n', b'\n'))
        with self.assertRaisesRegex(ValueError, 'inventory'):
            self.compare()
        path.write_bytes(old)
        (path.parent / 'first/generate.log').unlink()
        with self.assertRaisesRegex(ValueError, 'inventory'):
            self.compare()
        self.assertFalse(self.report.exists())

    def test_receipt_and_snapshot(self):
        folder, original = self.validations['windows']
        manifest = json.loads((folder / 'manifest.json').read_text())
        manifest['snapshot']['diff_sha256'] = 'c' * 64
        changed = self.publish(folder, manifest)
        with self.assertRaisesRegex(ValueError, 'receipt'):
            self.compare()
        self.validations['windows'] = (folder, changed)
        with self.assertRaisesRegex(ValueError, 'different build'):
            self.compare()

    def test_incomplete_or_substituted_build(self):
        folder, _ = self.validations['linux']
        manifest = json.loads((folder / 'manifest.json').read_text())
        del manifest['executables'][audit.TARGETS[0]]
        self.validations['linux'] = (folder, self.publish(folder, manifest))
        with self.assertRaisesRegex(ValueError, 'build identity'):
            self.compare()

    def test_rehashed_incomplete_cases_and_wrong_refusal(self):
        folder, _ = self.validations['windows']
        manifest = json.loads((folder / 'manifest.json').read_text())
        case = folder / 'cases' / audit.DUMP_ONLY_PRESETS[0]
        (case / 'm44-restart-123/restart.log').write_text('unrelated failure')
        manifest['files'] = audit.inventory(folder)
        self.validations['windows'] = (folder, self.publish(folder, manifest))
        with self.assertRaisesRegex(ValueError, 'unexpected refusal'):
            self.compare()
        shutil.rmtree(case)
        del manifest['cases'][case.name]
        manifest['files'] = audit.inventory(folder)
        self.validations['windows'] = (folder, self.publish(folder, manifest))
        with self.assertRaisesRegex(ValueError, 'Incomplete or extra'):
            self.compare()

    def test_rehashed_wrong_seed_and_resave(self):
        folder, _ = self.validations['linux']
        manifest = json.loads((folder / 'manifest.json').read_text())
        manifest['cases']['services']['seed'] = 8
        self.validations['linux'] = (folder, self.publish(folder, manifest))
        with self.assertRaisesRegex(ValueError, 'observations'):
            self.compare()
        (folder / 'cases/services/m44-restart-123/restart.mmsave').write_bytes(b'different')
        manifest['files'] = audit.inventory(folder)
        self.validations['linux'] = (folder, self.publish(folder, manifest))
        with self.assertRaisesRegex(ValueError, 'F9 re-save'):
            self.compare()
