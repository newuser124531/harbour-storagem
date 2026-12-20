#!/usr/bin/env python3
"""Portable local RPM provenance and target selection; no network or credentials."""
import hashlib
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def git_head():
    return subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()


def version():
    return (ROOT / 'VERSION').read_text().strip()


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            digest.update(chunk)
    return digest.hexdigest()


def select_target(text):
    names = sorted(set(re.findall(r'\bSailfishOS-[0-9]+(?:\.[0-9]+)+-aarch64\b', text)))
    if len(names) != 1:
        raise ValueError('Expected exactly one installed aarch64 target; found: ' + ', '.join(names))
    return names[0]


def select_device(text):
    blocks = re.split(r'(?m)(?=^\s*#\d+\s+")', text)
    names = []
    for block in blocks:
        m = re.match(r'^\s*#\d+\s+"([^"\n]+)"', block)
        if m and not re.search(r'\bemulator\b', block, re.I):
            names.append(m.group(1))
    if len(names) != 1:
        raise ValueError('Expected exactly one registered non-emulator device; set MEGAFISH_DEVICE explicitly.')
    return names[0]


def rpm_matches(path):
    return re.fullmatch(r'harbour-drivefish-for-mega-' + re.escape(version()) + r'-[^/]+\.aarch64\.rpm', path.name) is not None


def record(target):
    files = [p for p in (ROOT / 'RPMS').rglob('*.rpm') if rpm_matches(p)]
    if len(files) != 1:
        raise ValueError('Expected exactly one application aarch64 RPM; found: ' + ', '.join(map(str, files)))
    rpm = files[0]
    if rpm.is_symlink() or not rpm.is_file():
        raise ValueError('RPM is not a regular file')
    with rpm.open('rb') as stream:
        if stream.read(4) != b'\xed\xab\xee\xdb':
            raise ValueError('Invalid RPM lead magic')
    relative = rpm.relative_to(ROOT).as_posix()
    info = {'version': version(), 'commit': git_head(), 'target': target,
            'rpm': relative, 'sha256': sha256(rpm), 'kind': 'diagnostic-only'}
    dist = ROOT / 'dist'
    dist.mkdir(exist_ok=True)
    if version() in ('0.0.2', '0.0.2.1', '0.0.3', '0.0.3.1', '0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
        manifest = json.loads((dist / 'sdk-provenance.json').read_text())
        lock = json.loads((ROOT / 'third_party/sdk-probe-artifact.json').read_text())
        if version() in ('0.0.3', '0.0.3.1', '0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
            lock = json.loads((ROOT / 'third_party/auth-preview-artifact.json').read_text())
            if manifest.get('auth_preview') != lock:
                raise ValueError('Hardened SDK preview provenance mismatch')
        if manifest.get('input_probe_sha256') != lock['probe_sha256'] or manifest.get('sdk_commit') != lock['sdk_commit']:
            raise ValueError('SDK build provenance mismatch')
        if version() == '0.0.2.1' and (lock.get('probe_kind') != 'native-init-public-request-v1' or manifest.get('worker_source_sha256') != lock.get('worker_source_sha256')):
            raise ValueError('SDK worker provenance mismatch')
        info.update(kind='synthetic-account-preview' if version() in ('0.0.3', '0.0.3.1', '0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2') else ('sdk-worker-device-test' if version() == '0.0.2.1' else 'sdk-offline-device-test'), sdk_commit=lock['sdk_commit'], sdk_input_sha256=lock['probe_sha256'], sdk_provenance_sha256=sha256(dist / 'sdk-provenance.json'))
    if version() in ('0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
        from pin_live_worker import pin_file
        live = json.loads(pin_file(ROOT).read_text())
        if manifest.get('live_worker') != live or manifest.get('live_input_sha256') != live['probe_sha256']:
            raise ValueError('Live worker provenance mismatch')
        info.update(kind='disposable-account-gui-trial', live_input_sha256=live['probe_sha256'])
    (dist / 'build-info.json').write_text(json.dumps(info, indent=2) + '\n')
    (dist / 'latest-rpm.txt').write_text(relative + '\n')
    (dist / (rpm.name + '.sha256')).write_text(info['sha256'] + '  ' + rpm.name + '\n')
    return relative


def verify():
    info = json.loads((ROOT / 'dist/build-info.json').read_text())
    rel = pathlib.Path(info['rpm'])
    rpm = ROOT / rel
    if rel.is_absolute() or '..' in rel.parts or not rel.parts or rel.parts[0] != 'RPMS':
        raise ValueError('RPM path outside build output')
    if rpm.is_symlink() or not rpm.is_file() or not rpm_matches(rpm):
        raise ValueError('Missing or invalid application RPM')
    try:
        rpm.resolve().relative_to((ROOT / 'RPMS').resolve())
    except ValueError:
        raise ValueError('RPM resolves outside build output')
    if info['commit'] != git_head() or info['version'] != version():
        raise ValueError('Build belongs to another revision or version; rebuild first')
    if info['sha256'] != sha256(rpm):
        raise ValueError('RPM checksum mismatch; rebuild first')
    if (ROOT / 'dist/latest-rpm.txt').read_text().strip() != rel.as_posix():
        raise ValueError('RPM pointer mismatch')
    checksum = ROOT / 'dist' / (rpm.name + '.sha256')
    if checksum.read_text() != info['sha256'] + '  ' + rpm.name + '\n':
        raise ValueError('Checksum asset mismatch')
    if version() in ('0.0.2', '0.0.2.1', '0.0.3', '0.0.3.1', '0.0.3.2', '0.0.3.3', '0.0.4', '0.0.4.1', '0.0.4.2'):
        if info.get('sdk_provenance_sha256') != sha256(ROOT / 'dist/sdk-provenance.json'):
            raise ValueError('SDK provenance checksum mismatch')
    return rel.as_posix()


def main():
    command = sys.argv[1]
    if command == 'target': print(select_target(sys.stdin.read()))
    elif command == 'device': print(select_device(sys.stdin.read()))
    elif command == 'record': print(record(sys.argv[2]))
    elif command == 'verify': print(verify())
    else: raise ValueError('Unknown command')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError, KeyError, subprocess.SubprocessError, IndexError) as error:
        print('ERROR:', error, file=sys.stderr)
        sys.exit(1)
