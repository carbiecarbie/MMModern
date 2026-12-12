import json
from pathlib import Path
import tempfile
import unittest

import save_compatibility as audit


class CompatibilityTests(unittest.TestCase):
    def setUp(self):
        self.batches = {}
        for host, peer in (audit.PLATFORMS, audit.PLATFORMS[::-1]):
            for phase in audit.PHASES:
                source = dict(generate=None, history='archive', read=peer + '-generate')[phase]
                self.batches[host, phase] = (None, host + '-' + phase,
                                             dict(snapshot='rev', source=source, build=host))

    def validate(self):
        audit.pairings(self.batches, 'rev', 'archive')

    def test_pairing(self):
        self.validate()
        del self.batches['linux', 'read']
        with self.assertRaisesRegex(ValueError, 'both directions'):
            self.validate()

    def test_swapped_sources(self):
        for key, wrong in [('source', 'windows-generate'), ('build', 'different'), ('snapshot', 'changed')]:
            with self.subTest(key=key):
                record = self.batches['windows', 'read'][2]
                old, record[key] = record[key], wrong
                with self.assertRaises(ValueError):
                    self.validate()
                record[key] = old

    def test_receipts_and_bytes(self):
        with tempfile.TemporaryDirectory() as root:
            directory = Path(root)
            save = directory / 'file'
            save.write_bytes(b'first')
            manifest = directory / 'manifest.json'
            manifest.write_text(json.dumps(dict(version=1, platform='linux', phase='generate',
                                                files=audit.inventory(directory))))
            receipt = audit.digest(manifest)
            with self.assertRaisesRegex(ValueError, 'wrong receipt'):
                audit.verify(directory, '0' * 64, None)
            save.write_bytes(b'second')
            with self.assertRaisesRegex(ValueError, 'changed files'):
                audit.verify(directory, receipt, None)

    def test_incomplete_origins(self):
        with tempfile.TemporaryDirectory() as root:
            p = Path(root) / 'origins.json'
            p.write_text('{}')
            with self.assertRaisesRegex(ValueError, 'Missing'):
                audit.origins(p.parent, audit.digest(p))
            p.write_text(json.dumps({t: {'original': 'copy'} for t in audit.TAGS}))
            with self.assertRaisesRegex(ValueError, 'Duplicate'):
                audit.origins(p.parent, audit.digest(p))

    def test_first_field(self):
        with self.assertRaisesRegex(ValueError, 'Right: inventory'):
            audit.same({audit.CRC: 1, 'inventory': 1}, {audit.CRC: 2, 'inventory': 2}, 'Right')

    def test_first_input(self):
        with self.assertRaisesRegex(ValueError, 'read trace line 2: expected Up, got Left'):
            audit.same_trace(['Load', 'Up'], ['Load', 'Left', 'Down'], 'read')
        with self.assertRaisesRegex(ValueError, 'resume trace line 2'):
            audit.same_trace(['Load', 'Up'], ['Load'], 'resume')
