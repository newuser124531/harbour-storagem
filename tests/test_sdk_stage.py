import importlib.util
import json
import pathlib
import struct
import subprocess
import tarfile
import tempfile
import sys
import shutil
import unittest
import zipfile
from unittest.mock import patch
import io

ROOT = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('stage_sdk_probe', ROOT / 'tools/stage_sdk_probe.py')
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
sys.path.insert(0, str(ROOT / 'tools'))
import pin_sdk_worker as pin
sys.path.pop(0)


class StageTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = pathlib.Path(tmp.name)
        self.sdk = self.root / '.deps/mega-sdk'
        self.sdk.mkdir(parents=True)
        def git(*args):
            return subprocess.check_output(['git', '-C', str(self.sdk), *args], text=True).strip()
        git('init', '-q')
        (self.sdk / 'LICENSE').write_text('Synthetic licence fixture\n')
        git('add', '.')
        git('-c', 'user.name=Test', '-c', 'user.email=test@example.invalid', 'commit', '-qm', 'fixture')
        git('tag', 'vtest')
        git('remote', 'add', 'origin', 'https://example.invalid/sdk.git')
        archives = self.root / '.deps/source-archives'; archives.mkdir()
        with zipfile.ZipFile(archives / 'test.zip', 'w') as z:
            z.writestr('LICENSE.txt', 'Zip fixture\n')
        with tarfile.open(archives / 'test.tar.gz', 'w:gz') as t:
            data = b'Tar fixture\n'; item = tarfile.TarInfo('test/LICENSE'); item.size = len(data)
            t.addfile(item, io.BytesIO(data))
        self.out = self.root / '.sdk-build/probe'; self.out.mkdir(parents=True)
        self.binary = self.out / 'megafish-sdk-probe'
        header = bytearray(64); header[:6] = b'\x7fELF\x02\x01'
        struct.pack_into('<HH', header, 16, 3, 183)
        self.binary.write_bytes(header + b'synthetic not executable')
        (self.out / 'builder-image-id.txt').write_text('sha256:test\n')
        (self.out / 'container-name.txt').write_text('test\n')
        for name in ('sdk-zlib-header.diff', 'sdk-probe-zlib.diff', 'native-rpm-inventory.txt'):
            (self.out / name).write_text('fixture\n')
        self.lock = {'sdk_url': 'https://example.invalid/sdk.git', 'sdk_tag': 'vtest', 'sdk_commit': git('rev-parse', 'HEAD'), 'builder_image_id': 'sha256:test', 'probe_directory': '.sdk-build/probe', 'retained_container': 'test', 'probe_sha256': mod.sha256(self.binary), 'archives': {p.name: mod.sha256(p) for p in archives.iterdir()}}
        self.lockpath = self.root / 'lock.json'; self.lockpath.write_text(json.dumps(self.lock))
        self.destination = self.root / 'stage'
        for attr, value in [('ROOT', self.root), ('LOCK', self.lockpath)]:
            p = patch.object(mod, attr, value); p.start(); self.addCleanup(p.stop)

    def test_stage_verified(self):
        mod.stage(self.destination, 'sha256:test')
        manifest = json.loads((self.destination / 'sdk-provenance.json').read_text())
        self.assertEqual(manifest['input_probe_sha256'], self.lock['probe_sha256'])
        self.assertEqual(sum(manifest['upstream_notice_counts'].values()), 3)
        self.assertEqual((self.destination / 'megafish-sdk-probe').read_bytes(), self.binary.read_bytes())
        self.assertEqual((self.destination / 'megafish-sdk-probe').stat().st_mode & 0o777, 0o755)

    def test_tampered_probe_refused(self):
        self.binary.write_bytes(b'tampered')
        with self.assertRaisesRegex(ValueError, 'SHA-256 mismatch'):
            mod.stage(self.destination, 'sha256:test')
        self.assertFalse(self.destination.exists())

    def test_wrong_builder_refused(self):
        with self.assertRaisesRegex(ValueError, 'Builder image'):
            mod.stage(self.destination, 'sha256:other')

    def test_wrong_arch_refused_even_with_matching_hash(self):
        data = bytearray(self.binary.read_bytes()); struct.pack_into('<H', data, 18, 62)
        self.binary.write_bytes(data)
        self.lock['probe_sha256'] = mod.sha256(self.binary); self.lockpath.write_text(json.dumps(self.lock))
        with self.assertRaisesRegex(ValueError, 'AArch64'):
            mod.stage(self.destination, 'sha256:test')

    def test_archive_tampering_refused(self):
        (self.root / '.deps/source-archives/test.zip').write_bytes(b'changed')
        with self.assertRaisesRegex(ValueError, 'SHA-256 mismatch'):
            mod.stage(self.destination, 'sha256:test')

    def test_dirty_sdk_refused(self):
        (self.sdk / 'LICENSE').write_text('dirty')
        with self.assertRaisesRegex(ValueError, 'clean pinned release'):
            mod.stage(self.destination, 'sha256:test')

    def test_notice_escape_refused(self):
        with self.assertRaisesRegex(ValueError, 'Unsafe notice path'):
            mod.write_notice(self.destination, '../LICENSE', b'fixture')

    def test_worker_pin_and_stage(self):
        self._worker_pin_and_stage(self.root)

    def test_worker_pin_and_stage_symlinked_root(self):
        # Reproduce macOS /var -> /private/var spelling differences on any
        # platform, without relying on the host's temporary-directory layout.
        alias = self.root / 'repository-alias'
        alias.symlink_to(self.root.resolve(), target_is_directory=True)
        self._worker_pin_and_stage(alias)

    def _worker_pin_and_stage(self, pin_root):
        # Synthetic build evidence, never an executable from a mirror.
        (self.root / 'VERSION').write_text('0.0.2.1\n')
        source_dir = self.root / 'sdk-probe'; source_dir.mkdir()
        for name in ('worker.cpp', 'worker-target.cmake'):
            shutil.copyfile(ROOT / 'sdk-probe' / name, source_dir / name)
        prior = self.root / '.sdk-build/verified-probe.KX1VS2'
        shutil.copytree(self.out, prior)
        (prior / 'runtime-dependencies.txt').write_text('libc.so.6 => /lib/libc.so.6 (0x1234)\n')
        out = self.root / '.sdk-build/worker-v0021.test123'
        shutil.copytree(self.out, out)
        binary = out / 'megafish-sdk-probe'
        binary.write_bytes(binary.read_bytes() + b'new worker')
        (out / 'worker-sha256.txt').write_text(mod.sha256(binary) + '\n')
        (out / 'runtime-dependencies.txt').write_text('libc.so.6 => /lib/libc.so.6 (0x4321)\n')
        (out / 'elf-versions.txt').write_text('synthetic version nodes\n')
        self.lock.update(probe_kind=pin.KIND, probe_sha256='PENDING_LOCAL_BUILD',
                         probe_directory='PENDING_LOCAL_BUILD',
                         worker_source_sha256=mod.sha256(source_dir / 'worker.cpp'),
                         worker_target_sha256=mod.sha256(source_dir / 'worker-target.cmake'))
        self.lockpath.write_text(json.dumps(self.lock))
        with patch.object(pin, 'ROOT', pin_root), patch.object(pin, 'LOCK', self.lockpath), patch.object(pin, 'BASELINE', prior), patch.object(pin, 'BASELINE_HASH', mod.sha256(prior / 'megafish-sdk-probe')):
            (out / 'runtime-dependencies.txt').write_text('libc.so.6 => /lib/libc.so.6 (0x4321)\nlibunexpected.so.1 => /lib/libunexpected.so.1 (0x4322)\n')
            with self.assertRaisesRegex(ValueError, 'New dynamic library'):
                pin.record(out)
            self.assertEqual(json.loads(self.lockpath.read_text())['probe_sha256'], 'PENDING_LOCAL_BUILD')
            (out / 'runtime-dependencies.txt').write_text('libc.so.6 => /lib/libc.so.6 (0x4321)\n')
            pin.record(out)
            self.assertEqual(json.loads(self.lockpath.read_text())['probe_directory'],
                             '.sdk-build/worker-v0021.test123')
            with self.assertRaisesRegex(ValueError, 'already pinned'):
                pin.record(out)
        mod.stage(self.destination, 'sha256:test')
        manifest = json.loads((self.destination / 'sdk-provenance.json').read_text())
        self.assertEqual(manifest['input_probe_sha256'], mod.sha256(binary))
        self.assertEqual(manifest['worker_source_sha256'], self.lock['worker_source_sha256'])

    def test_new_release_refuses_old_or_pending_artifact(self):
        (self.root / 'VERSION').write_text('0.0.2.1\n')
        with self.assertRaisesRegex(ValueError, 'Build and pin'):
            mod.stage(self.destination, 'sha256:test')
        self.lock['probe_kind'] = 'native-init-public-request-v1'
        self.lock['probe_sha256'] = 'PENDING_LOCAL_BUILD'
        self.lockpath.write_text(json.dumps(self.lock))
        with self.assertRaisesRegex(ValueError, 'Build and pin'):
            mod.stage(self.destination, 'sha256:test')

    def test_preview_stage_uses_hardened_worker(self):
        self._preview_stage(False)

    def test_live_stage_requires_live_pin_and_packages_both_workers(self):
        self._preview_stage(True)

    def test_navigation_release_still_requires_both_workers(self):
        self._preview_stage(True, version='0.0.3.3')

    def test_download_release_requires_live_worker(self):
        self._preview_stage(True, version='0.0.4')

    def test_upload_release_requires_live_worker(self):
        self._preview_stage(True, version='0.0.4.1')

    def test_management_release_requires_live_worker(self):
        self._preview_stage(True, version='0.0.4.2')

    def _preview_stage(self, live, version=None):
        sys.path.insert(0, str(ROOT / 'tools'))
        self.addCleanup(lambda: sys.path.pop(0))
        import pin_auth_preview as preview
        (self.root / 'VERSION').write_text((version or ('0.0.3.2' if live else '0.0.3.1')) + '\n')
        sources = self.root / 'sdk-probe'; sources.mkdir()
        for name in ('worker.cpp', 'worker-target.cmake'):
            shutil.copyfile(ROOT / 'sdk-probe' / name, sources / name)
        (self.out / 'elf-versions.txt').write_text('original versions')
        self.lock.update(probe_kind=pin.KIND, worker_source_sha256=mod.sha256(sources/'worker.cpp'), worker_target_sha256=mod.sha256(sources/'worker-target.cmake'), elf_versions_sha256=mod.sha256(self.out/'elf-versions.txt'))
        self.lockpath.write_text(json.dumps(self.lock))
        auth_out = self.root / '.sdk-build/auth'; auth_out.mkdir()
        hardened = auth_out/'megafish-auth-qualify'; hardened.write_bytes(self.binary.read_bytes()+b'hardened fixture')
        for name in preview.EVIDENCE: (auth_out/name).write_text('evidence '+name)
        auth_pin = dict(kind='hardened-public-only-account-preview-v1', builder_image_id='sha256:test', sdk_commit=self.lock['sdk_commit'], probe_directory='.sdk-build/auth', probe_sha256=mod.sha256(hardened), evidence_sha256={n:mod.sha256(auth_out/n) for n in preview.EVIDENCE})
        (self.root/'third_party').mkdir(); (self.root/'third_party/auth-preview-artifact.json').write_text(json.dumps(auth_pin))
        with patch.object(preview,'derive',return_value=auth_pin):
            if live:
                import pin_live_worker as live_mod
                with self.assertRaises((ValueError,OSError)):
                    mod.stage(self.destination,'sha256:test')
                shutil.rmtree(self.destination)
                live_out=self.root/'.sdk-build/live.Test1234';live_out.mkdir()
                live_bin=live_out/'megafish-live-worker';live_bin.write_bytes(self.binary.read_bytes()+b'live fixture')
                for name in live_mod.EVIDENCE:(live_out/name).write_text('live evidence '+name)
                live_pin=dict(probe_sha256=mod.sha256(live_bin),evidence_sha256={n:mod.sha256(live_out/n) for n in live_mod.EVIDENCE})
                with patch.object(live_mod,'verified',return_value=(live_pin,live_out)):
                    mod.stage(self.destination,'sha256:test')
            else:
                mod.stage(self.destination,'sha256:test')
        manifest=json.loads((self.destination/'sdk-provenance.json').read_text())
        if live:
            self.assertEqual(manifest['live_worker'],live_pin)
            self.assertEqual(manifest['live_input_sha256'],mod.sha256(live_bin))
            self.assertEqual((self.destination/'megafish-live-worker').read_bytes(),live_bin.read_bytes())
            self.assertIn('live-elf-hardening.txt',manifest['evidence_sha256'])
        self.assertEqual(manifest['input_probe_sha256'],mod.sha256(hardened))
        self.assertEqual(manifest['original_probe_sha256'],mod.sha256(self.binary))
        self.assertEqual((self.destination/'megafish-sdk-probe').read_bytes(),hardened.read_bytes())
        self.assertEqual((self.destination/'megafish-sdk-probe').stat().st_mode & 0o777,0o755)
        self.assertIn('auth-elf-hardening.txt',manifest['evidence_sha256'])

    def test_packaging_and_ui_match(self):
        spec = (ROOT / 'rpm/harbour-drivefish-for-mega.spec').read_text()
        cpp = (ROOT / 'src/diagnostics.cpp').read_text()
        helper = '/usr/libexec/harbour-megafish/megafish-sdk-probe'
        self.assertIn(helper, spec)
        self.assertIn(helper, cpp)
        self.assertIn('QProcessEnvironment environment;', cpp)
        self.assertIn('Qt 5.6', cpp)
        self.assertIn('No account or network request.', cpp)
        self.assertIn('tools/stage_sdk_probe.py', (ROOT / 'tools/build.sh').read_text())


if __name__ == '__main__': unittest.main()
