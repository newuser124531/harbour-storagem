#!/usr/bin/env python3
"""Stage the native worker, image helpers, notices and build evidence."""

import json
from pathlib import Path
import re
import shutil
import subprocess
import sys

from build_inputs import archive_notices, require_aarch64, require_hash, sdk_notices, sha256

ROOT = Path(__file__).resolve().parents[1]
BUILDER = ('ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64@'
           'sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008')
SDK_LOCK = dict(line.split('=', 1) for line in
                (ROOT / 'third_party/mega-sdk.lock').read_text().splitlines()
                if line.startswith('MEGA_SDK_'))
ARCHIVE_PINS = dict(line.split()[:2] for line in
                    (ROOT / 'third_party/sdk-archives.lock').read_text().splitlines()
                    if line and not line.startswith('#'))


def stage_binary(source, directory):
    require_aarch64(source)
    checksum = sha256(source)
    target = directory / source.name
    shutil.copyfile(source, target)
    target.chmod(0o755)
    require_hash(target, checksum)
    return checksum


def main():
    dest, out, sdk, archives = map(Path, sys.argv[1:5])
    image_ref, image_id = sys.argv[5:7]
    profile = sys.argv[7] if len(sys.argv) > 7 else 'full'
    pins = ARCHIVE_PINS.copy()
    if profile == 'harbour':
        pins.update(line.split()[:2] for line in (ROOT / 'third_party/harbour-archives.lock').read_text().splitlines()
                    if line and not line.startswith('#'))
        name, digest, _ = (ROOT / 'third_party/pdf-reader.lock').read_text().split()
        pins[name] = digest
    elif profile != 'full':
        raise SystemExit('Unknown package profile.')
    if image_ref != BUILDER or not re.fullmatch(r'sha256:[0-9a-f]{64}', image_id):
        raise SystemExit('Unexpected builder identity.')
    revision = subprocess.check_output(['git', '-C', str(sdk), 'rev-parse', 'HEAD'], text=True).strip()
    if not re.fullmatch(r'[0-9a-f]{40}', revision) or revision != SDK_LOCK['MEGA_SDK_COMMIT']:
        raise SystemExit('Unexpected MEGA SDK revision.')
    sdk_licence_hash = sha256(ROOT / 'third_party/MEGA-SDK-LICENSE')
    require_hash(sdk / 'LICENSE', sdk_licence_hash)

    dest.mkdir()
    notices = dest / 'notices'
    counts = {'mega-sdk': sdk_notices(sdk, notices / 'mega-sdk')}
    for name, pin in pins.items():
        require_hash(archives / name, pin)
        counts[name] = archive_notices(archives / name, notices / name)

    crypto = out / 'vault-crypto'
    if not (crypto / 'include/sodium.h').is_file() or not (crypto / 'libsodium.a').is_file():
        raise SystemExit('Missing verified vault library or headers.')
    shutil.copytree(crypto, dest / 'vault-crypto')
    if profile == 'harbour':
        pdf = out / 'pdf-reader'
        pdf_libraries = ('libmupdf.a', 'libmupdf-third.a')
        if not all((pdf / name).is_file() for name in pdf_libraries):
            raise SystemExit('Missing verified PDF reader libraries.')
        shutil.copytree(pdf, dest / 'pdf-reader')

    worker = 'drivefish-live-worker'
    worker_checksum = stage_binary(out / worker, dest)
    checks = ('hardening', 'dependencies', 'versions', 'caps')
    evidence = notices / 'ci-build-evidence'
    evidence.mkdir()
    for report in out.glob('*.txt'):
        shutil.copyfile(report, evidence / report.name)

    codec_sources = {}
    for row in (ROOT / 'third_party/image-codecs.lock').read_text().splitlines():
        if not row or row.startswith('#'):
            continue
        name, digest, url = row.split()
        require_hash(archives / name, digest)
        codec_sources[name] = dict(sha256=digest, url=url)
    codecs = out / 'image-codecs'
    target = dest / 'image-codecs'
    target.mkdir()
    library, = codecs.glob('libraw_r.so.*')
    binaries = [codecs / 'drivefish-preview', library]
    codec_files = {binary.name: stage_binary(binary, target) for binary in binaries}
    shutil.copytree(codecs / 'notices', notices / 'image-codecs')

    manifest = {
        'schema': 2,
        'kind': 'native-ci-build',
        'sdk_commit': revision,
        'sdk_version': SDK_LOCK['MEGA_SDK_TAG'].lstrip('v'),
        'sdk_licence_sha256': sdk_licence_hash,
        'builder_image_ref': image_ref,
        'builder_image_id': image_id,
        'source_commit': subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
        'transport_patch_sha256': sha256(ROOT / 'third_party/patches/mega-sdk-strict-transport.patch'),
        'archive_sha256': pins,
        'rpm_profile': profile,
        'notices': counts,
        'workers': {worker: dict(sha256=worker_checksum,
                                 evidence={check: sha256(out / f'{worker}-{check}.txt') for check in checks})},
        'vault_library_sha256': sha256(crypto / 'libsodium.a'),
        'qualification': 'Pinned-source build with offline checks. Input hashes may differ after RPM stripping.',
        'image_codecs': dict(sources=codec_sources, binaries=codec_files,
                             patches={patch.name: sha256(patch) for patch in sorted(
                                 (ROOT / 'third_party/patches/libraw').glob('*.patch'))}),
    }
    if profile == 'harbour':
        manifest['pdf_reader_sha256'] = {name: sha256(pdf / name) for name in pdf_libraries}
    (dest / 'sdk-provenance.json').write_text(json.dumps(manifest, indent=2) + '\n')


if __name__ == '__main__':
    main()
