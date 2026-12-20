import hashlib
import pathlib
import runpy
import struct
import tempfile
import unittest
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
inputs = runpy.run_path(str(ROOT / 'tools/build_inputs.py'))


class BuildInputTests(unittest.TestCase):
    def test_worker_architecture_and_checksum(self):
        with tempfile.TemporaryDirectory() as temporary:
            path = pathlib.Path(temporary) / 'drivefish-live-worker'
            header = bytearray(64)
            header[:6] = b'\x7fELF\x02\x01'
            struct.pack_into('<HH', header, 16, 3, 183)
            checksum = hashlib.sha256(header).hexdigest()
            path.write_bytes(header)
            inputs['require_aarch64'](path)
            inputs['require_hash'](path, checksum)

            struct.pack_into('<H', header, 18, 62)
            path.write_bytes(header)
            with self.assertRaises(ValueError):
                inputs['require_aarch64'](path)
            with self.assertRaises(ValueError):
                inputs['require_hash'](path, checksum)

    def test_notice_paths(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = pathlib.Path(temporary)
            archive = root / 'source.zip'
            notices = root / 'notices'
            with zipfile.ZipFile(archive, 'w') as source:
                source.writestr('upstream/COPYING', 'Upstream licence')
            self.assertEqual(inputs['archive_notices'](archive, notices), 1)
            self.assertEqual((notices / 'upstream/COPYING').read_text(), 'Upstream licence')

            with zipfile.ZipFile(archive, 'w') as source:
                source.writestr('../COPYING', 'Unexpected path')
            with self.assertRaises(ValueError):
                inputs['archive_notices'](archive, notices)
            self.assertFalse((root / 'COPYING').exists())
