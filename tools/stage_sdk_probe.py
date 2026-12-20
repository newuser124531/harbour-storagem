#!/usr/bin/env python3
"""Stage the developer's exact known successful offline probe. No network or execution."""
import hashlib
import json
import os
import pathlib
import re
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
LOCK = ROOT / 'third_party/sdk-probe-artifact.json'


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def require_hash(path, expected):
    if path.is_symlink() or not path.is_file() or sha256(path) != expected:
        raise ValueError('Missing or SHA-256 mismatch: ' + str(path))


def require_aarch64(path):
    with path.open('rb') as stream:
        header = stream.read(64)
    if (len(header) != 64 or header[:6] != b'\x7fELF\x02\x01'
            or struct.unpack_from('<H', header, 18)[0] != 183
            or struct.unpack_from('<H', header, 16)[0] not in (2, 3)):
        raise ValueError('Expected 64-bit little-endian AArch64 ELF executable')


def git(sdk, *args):
    return subprocess.check_output(['git', '-C', str(sdk), *args], text=True).strip()


def is_notice(name):
    name = name.lower()
    return bool(re.match(r'^(?:licen[cs]e|copying|copyright|notice|unlicense)(?:[._-].*|$)', name))


def safe_path(name):
    p = pathlib.PurePosixPath(name)
    if p.is_absolute() or '..' in p.parts or '\\' in name or not p.parts:
        raise ValueError('Unsafe notice path: ' + name)
    return p


def write_notice(destination, relative, data):
    if not data or len(data) > 2 * 1024 * 1024:
        raise ValueError('Empty or unexpectedly large notice: ' + str(relative))
    path = destination / safe_path(str(relative))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def archive_notices(archive, destination):
    count = 0
    if archive.suffix == '.zip':
        with zipfile.ZipFile(archive) as z:
            for item in z.infolist():
                if item.is_dir() or not is_notice(pathlib.PurePosixPath(item.filename).name):
                    continue
                mode = item.external_attr >> 16
                if stat.S_ISLNK(mode) or item.file_size > 2 * 1024 * 1024:
                    raise ValueError('Invalid zip notice: ' + item.filename)
                write_notice(destination, item.filename, z.read(item))
                count += 1
    else:
        with tarfile.open(archive, 'r:*') as t:
            for item in t:
                if not item.isfile() or not is_notice(pathlib.PurePosixPath(item.name).name):
                    continue
                if item.size > 2 * 1024 * 1024:
                    raise ValueError('Oversized tar notice: ' + item.name)
                with t.extractfile(item) as stream:
                    write_notice(destination, item.name, stream.read())
                count += 1
    if not count:
        raise ValueError('No upstream licence/notice found in ' + archive.name)
    return count


def sdk_notices(sdk, destination):
    count = 0
    for parent, dirs, files in os.walk(sdk, followlinks=False):
        dirs[:] = sorted(d for d in dirs if not d.startswith('.') and not (pathlib.Path(parent) / d).is_symlink())
        for filename in sorted(files):
            if not is_notice(filename):
                continue
            file = pathlib.Path(parent) / filename
            if file.is_symlink() or not file.is_file():
                continue
            if file.stat().st_size > 2 * 1024 * 1024:
                raise ValueError('Oversized SDK notice: ' + str(file))
            write_notice(destination, file.relative_to(sdk), file.read_bytes())
            count += 1
    if not count:
        raise ValueError('No SDK licence/notice found')
    return count


def stage(destination, image_id):
    if (ROOT / 'VERSION').is_file() and not (ROOT / 'VERSION').read_text().strip().startswith('0.0.'):
        raise ValueError('Current versions require fresh native CI artifacts, not historical workstation pins')
    lock = json.loads(LOCK.read_text())
    if image_id != lock['builder_image_id']:
        raise ValueError('Builder image differs from validated probe image')
    sdk = ROOT / '.deps/mega-sdk'
    if (git(sdk, 'rev-parse', 'HEAD') != lock['sdk_commit']
            or git(sdk, 'remote', 'get-url', 'origin') != lock['sdk_url']
            or git(sdk, 'rev-parse', lock['sdk_tag'] + '^{commit}') != lock['sdk_commit']
            or git(sdk, 'status', '--porcelain', '--untracked-files=normal')):
        raise ValueError('SDK checkout does not match the clean pinned release')
    submodules = subprocess.check_output(['git', '-C', str(sdk), 'submodule', 'status', '--recursive'], text=True)
    if any(line and line[0] != ' ' for line in submodules.splitlines()):
        raise ValueError('SDK submodule checkout mismatch')
    if (ROOT / 'VERSION').is_file() and (ROOT / 'VERSION').read_text().strip() in ('0.0.2.1', '0.0.3', '0.0.3.1', '0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
        if lock.get('probe_kind') != 'native-init-public-request-v1' or not re.fullmatch(r'[a-f0-9]{64}', lock.get('probe_sha256', '')):
            raise ValueError('Build and pin the new worker with tools/build-sdk-worker.sh first')
        require_hash(ROOT / 'sdk-probe/worker.cpp', lock['worker_source_sha256'])
        require_hash(ROOT / 'sdk-probe/worker-target.cmake', lock['worker_target_sha256'])
    out = ROOT / lock['probe_directory']
    if lock.get('probe_kind') == 'native-init-public-request-v1':
        require_hash(out / 'elf-versions.txt', lock['elf_versions_sha256'])
    binary = out / 'megafish-sdk-probe'
    require_hash(binary, lock['probe_sha256'])
    require_aarch64(binary)
    if ((out / 'builder-image-id.txt').read_text().strip() != image_id
            or (out / 'container-name.txt').read_text().strip() != lock['retained_container']):
        raise ValueError('Probe build metadata mismatch')
    for name, expected in lock['archives'].items():
        require_hash(ROOT / '.deps/source-archives' / name, expected)
    if destination.exists():
        raise ValueError('Stage directory already exists')
    destination.mkdir(parents=True)
    target = destination / 'megafish-sdk-probe'
    shutil.copyfile(binary, target)
    target.chmod(0o755)
    require_hash(target, lock['probe_sha256'])
    notices = destination / 'notices'
    counts = {'mega-sdk': sdk_notices(sdk, notices / 'mega-sdk')}
    for name in lock['archives']:
        counts[name] = archive_notices(ROOT / '.deps/source-archives' / name, notices / name)
    # Retain only small, reviewed categories of local build evidence; no raw logs.
    evidence = destination / 'evidence'
    evidence.mkdir()
    for name in ('sdk-zlib-header.diff', 'sdk-probe-zlib.diff', 'native-rpm-inventory.txt'):
        src = out / name
        if src.is_symlink() or not src.is_file() or src.stat().st_size > 2 * 1024 * 1024:
            raise ValueError('Missing or invalid build evidence: ' + name)
        shutil.copyfile(src, evidence / name)
    if lock.get('probe_kind') == 'native-init-public-request-v1':
        shutil.copyfile(out / 'elf-versions.txt', evidence / 'elf-versions.txt')
    manifest = dict(lock, upstream_notice_counts=counts, submodules=submodules.splitlines(),
                    packaged_file='megafish-sdk-probe',
                    input_probe_sha256=sha256(target),
                    evidence_sha256={p.name: sha256(p) for p in sorted(evidence.iterdir())},
                    rpm_note='RPM build tooling may strip the ELF; hash refers to staged input, not installed bytes.',
                    security_status='DIAGNOSTIC ONLY; upstream signatures, RPM provenance, vulnerability and licence review incomplete.')
    if (ROOT / 'VERSION').is_file() and (ROOT / 'VERSION').read_text().strip() in ('0.0.3', '0.0.3.1', '0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
        from pin_auth_preview import derive, EVIDENCE
        auth_pin = json.loads((ROOT / 'third_party/auth-preview-artifact.json').read_text())
        if auth_pin != derive(ROOT) or auth_pin['builder_image_id'] != image_id:
            raise ValueError('Hardened SDK local pin mismatch')
        auth_out = ROOT / auth_pin['probe_directory']
        source = auth_out / 'megafish-auth-qualify'
        require_hash(source, auth_pin['probe_sha256'])
        require_aarch64(source)
        shutil.copyfile(source, target)
        require_hash(target, auth_pin['probe_sha256'])
        for name in EVIDENCE:
            src = auth_out / name
            require_hash(src, auth_pin['evidence_sha256'][name])
            shutil.copyfile(src, evidence / ('auth-' + name))
        manifest.update(original_probe_sha256=manifest['input_probe_sha256'],
                        input_probe_sha256=sha256(target),
                        auth_preview=auth_pin, packaged_kind=auth_pin['kind'],
                        evidence_sha256={p.name: sha256(p) for p in sorted(evidence.iterdir())},
                        security_status='SYNTHETIC ACCOUNT PREVIEW ONLY; independent provenance and real account security unresolved.')
    if (ROOT / 'VERSION').is_file() and (ROOT / 'VERSION').read_text().strip() in ('0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
        from pin_live_worker import verified, EVIDENCE as LIVE_EVIDENCE
        live_pin, live_out = verified(ROOT)
        live_target = destination / 'megafish-live-worker'
        shutil.copyfile(live_out / live_target.name, live_target)
        live_target.chmod(0o755)
        require_hash(live_target, live_pin['probe_sha256'])
        for name in LIVE_EVIDENCE:
            require_hash(live_out / name, live_pin['evidence_sha256'][name])
            shutil.copyfile(live_out / name, evidence / ('live-' + name))
        manifest.update(live_worker=live_pin, live_input_sha256=sha256(live_target),
                        evidence_sha256={p.name: sha256(p) for p in sorted(evidence.iterdir())},
                        security_status='DISPOSABLE ACCOUNT GUI TRIAL ONLY; real session persistence and independent security verification unresolved.')
    (destination / 'sdk-provenance.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print('SDK stage: verified exact developer-built AArch64 SDK helper, source archives and pinned checkout.')
    print('Collected upstream licence/notice files:', sum(counts.values()))


if __name__ == '__main__':
    try:
        if len(sys.argv) != 3:
            raise ValueError('Usage: stage_sdk_probe.py DESTINATION BUILDER_IMAGE_ID')
        stage(pathlib.Path(sys.argv[1]), sys.argv[2])
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError, tarfile.TarError, zipfile.BadZipFile) as exc:
        print('BLOCKED:', exc, file=sys.stderr)
        sys.exit(1)
