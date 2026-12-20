#!/usr/bin/env python3
"""Pin the local worker produced by the retained offline target build.

A local hash binds the reviewed source/build output. It is not a release
signature or independent reproducibility proof. Do not pin downloaded binaries.
"""
import json
import pathlib
import re
import sys
import tempfile
import os
from stage_sdk_probe import ROOT, LOCK, require_hash, require_aarch64, sha256

KIND = 'native-init-public-request-v1'
BASELINE = ROOT / '.sdk-build/verified-probe.KX1VS2'
BASELINE_HASH = 'e99bc4d7371b156d9514b713b34d60f37a97c050af8c68129045f6e44a8aef6a'


def preflight():
    lock = json.loads(LOCK.read_text())
    if lock.get('probe_kind') != KIND:
        raise ValueError('Expected new worker lock, not previous offline probe')
    if lock.get('probe_sha256') != 'PENDING_LOCAL_BUILD':
        raise ValueError('Worker already pinned. Do not overwrite the pin; use the existing artifact or review a new revision.')
    require_hash(BASELINE / 'megafish-sdk-probe', BASELINE_HASH)
    for name, expected in lock['archives'].items():
        require_hash(ROOT / '.deps/source-archives' / name, expected)
    require_hash(ROOT / 'sdk-probe/worker.cpp', lock['worker_source_sha256'])
    require_hash(ROOT / 'sdk-probe/worker-target.cmake', lock['worker_target_sha256'])
    return lock


def runtime_sonames(text):
    if 'not found' in text:
        raise ValueError('Unresolved dynamic dependency')
    libs = set(re.findall(r'^\s*(\S+\.so(?:\.\d+)*)\s+=>\s+/', text, re.M))
    if not libs:
        raise ValueError('Missing runtime dependency inventory')
    return libs


def record(out):
    lock = preflight()
    out = out.resolve(strict=True)
    if out.parent != (ROOT / '.sdk-build').resolve() or not re.fullmatch(r'worker-v0021\.[A-Za-z0-9]+', out.name):
        raise ValueError('Unexpected worker output location')
    binary = out / 'megafish-sdk-probe'
    expected = (out / 'worker-sha256.txt').read_text().strip()
    if not re.fullmatch(r'[a-f0-9]{64}', expected):
        raise ValueError('Invalid target worker checksum')
    require_hash(binary, expected)
    require_aarch64(binary)
    if ((out / 'builder-image-id.txt').read_text().strip() != lock['builder_image_id'] or
            (out / 'container-name.txt').read_text().strip() != lock['retained_container']):
        raise ValueError('Build metadata mismatch')
    old = runtime_sonames((BASELINE / 'runtime-dependencies.txt').read_text())
    new = runtime_sonames((out / 'runtime-dependencies.txt').read_text())
    if new - old:
        raise ValueError('New dynamic library requires review: ' + ', '.join(sorted(new - old)))
    # The prior device inventory verified these packages. New symbol versions
    # are recorded separately, not assumed to be present from the old test.
    # Both operands must be canonical: macOS /var is a symlink to
    # /private/var, and temporary directories may use either spelling.
    lock.update(probe_directory=out.relative_to(ROOT.resolve(strict=True)).as_posix(), probe_sha256=expected,
                previous_probe_sha256=BASELINE_HASH,
                elf_versions_sha256=sha256(out / 'elf-versions.txt'),
                runtime_sonames=sorted(new),
                qualification='Locally built in retained offline Sailfish builder; handle conversion and SDK construction/destruction tested there. Public SDK request and device lock observer pending. No independent signature or reproducibility approval.')
    fd, tmp = tempfile.mkstemp(prefix='.worker-lock.', dir=str(LOCK.parent))
    try:
        with os.fdopen(fd, 'w') as stream:
            stream.write(json.dumps(lock, indent=2) + '\n')
        os.replace(tmp, LOCK)
    finally:
        if os.path.exists(tmp):
            os.unlink(tmp)
    print('Local worker SHA-256:', expected)
    print('System dynamic libraries:', ', '.join(sorted(new)))


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['preflight']:
            preflight()
        elif len(sys.argv) == 3 and sys.argv[1] == 'record':
            record(pathlib.Path(sys.argv[2]))
        else:
            raise ValueError('Usage: pin_sdk_worker.py preflight | record OUTPUT')
    except (OSError, ValueError, KeyError) as exc:
        print('BLOCKED:', exc, file=sys.stderr)
        sys.exit(1)
