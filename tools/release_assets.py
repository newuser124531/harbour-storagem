#!/usr/bin/env python3
"""Verify the local release and reconcile it with the GitHub asset inventory."""

import json
from pathlib import Path
import re
import sys

from build_inputs import sha256

TARGET = 'SailfishOS-5.2.0.15-aarch64'
BUILD_KIND = 'native-rpm-build'


def check(condition, message):
    if not condition:
        raise ValueError(message)


def record(directory, version, head, fuse, tracker_source, source_name, profile='full'):
    root = Path(directory)
    rpm, = root.glob('*.rpm')
    tracker = Path(tracker_source).read_bytes()
    check(f'Release version `{version}`'.encode() in tracker.splitlines(),
          'Update the feature tracker for this version before building.')

    rpm_hash = sha256(rpm)
    source_hash = sha256(root / source_name)
    for name, digest in ((rpm.name, rpm_hash), (source_name, source_hash)):
        (root / (name + '.sha256')).write_text(f'{digest}  {name}\n')
    tracker_path = root / f'storagem-{version}-feature-tracker.md'
    tracker_path.write_bytes(tracker)
    data = dict(version=version, commit=head, target=TARGET,
                rpm=rpm.name, sha256=rpm_hash, corresponding_source=source_name,
                corresponding_source_sha256=source_hash,
                sdk_provenance_sha256=sha256(root / 'sdk-provenance.json'),
                feature_tracker_sha256=sha256(tracker_path), fuse=fuse == 'yes',
                kind=BUILD_KIND, profile=profile)
    (root / 'build-info.json').write_text(json.dumps(data, indent=2) + '\n')


def verify(directory, version, head, profile='full'):
    root = Path(directory)
    manifest = root / 'build-info.json'
    check(manifest.is_file() and not manifest.is_symlink(),
          'Expected a regular file: build-info.json.')
    data = json.loads(manifest.read_text())
    check(data['version'] == version and data['commit'] == head,
          'The staged build belongs to a different version or commit.')
    check(data['target'] == TARGET and data['kind'] == BUILD_KIND and isinstance(data['fuse'], bool),
          'Build metadata does not describe the expected native target.')
    check(data['profile'] == profile and profile in ('full', 'harbour'),
          'The package was built for a different distribution profile.')

    rpm = data['rpm']
    source = f'storagem-{version}-corresponding-source.tar.gz'
    tracker = f'storagem-{version}-feature-tracker.md'
    check(re.fullmatch(rf'harbour-storagem-{re.escape(version)}-[A-Za-z0-9._-]+\.aarch64\.rpm', rpm),
          'Unexpected ARM64 package name.')
    check(data['corresponding_source'] == source, 'Unexpected corresponding source archive.')

    build_hashes = {rpm: data['sha256'], source: data['corresponding_source_sha256'],
                    tracker: data['feature_tracker_sha256'],
                    'sdk-provenance.json': data['sdk_provenance_sha256']}
    names = set(build_hashes) | {rpm + '.sha256', source + '.sha256', manifest.name}
    check(set(p.name for p in root.iterdir()) == names, 'The staged release should contain exactly seven files.')
    for name in names:
        path = root / name
        check(path.is_file() and not path.is_symlink(), f'Expected a regular file: {name}.')
    hashes = {name: sha256(root / name) for name in sorted(names)}
    for name, digest in build_hashes.items():
        check(hashes[name] == digest, f'Build checksum mismatch: {name}.')
    for name in (rpm, source):
        check((root / (name + '.sha256')).read_text() == f'{hashes[name]}  {name}\n',
              f'Checksum file mismatch: {name}.')
    tracker_bytes = (root / tracker).read_bytes()
    check(tracker_bytes == Path('docs/FEATURE-TRACKER.md').read_bytes() and
          f'Release version `{version}`'.encode() in tracker_bytes.splitlines(),
          'The staged feature tracker must match this version and checkout.')
    return {name: 'sha256:' + value for name, value in hashes.items()}


def missing(expected, release):
    unmatched = json.loads(expected)
    for asset in json.loads(release)['assets']:
        name = asset['name']
        check(name in unmatched and asset['state'] == 'uploaded' and asset['digest'] == unmatched.get(name),
              f'GitHub already has a different or incomplete asset: {name}.')
        del unmatched[name]
    return sorted(unmatched)


def harbour_report(expected, report_path, manifest, revision):
    assets = json.loads(expected)
    info = json.loads(Path(manifest).read_text())
    report = Path(report_path)
    check(report.is_file() and not report.is_symlink(), 'Run the official Harbour validator on this RPM first.')
    lines = report.read_text().splitlines()
    rpm = info['rpm']
    check(info['profile'] == 'harbour' and assets.get(rpm) == 'sha256:' + info['sha256'],
          'The validation report needs a verified Harbour candidate.')
    check(lines[:2] == [f'Validator revision: {Path(revision).read_text().strip()}',
                        f"RPM SHA-256: {info['sha256']}"] and
          f'Validation succeeded: /candidate/{rpm}' in lines and
          not any(line.startswith('Validation failed:') for line in lines),
          'The official validator report does not confirm this RPM.')
    assets['harbour-validation.txt'] = 'sha256:' + sha256(report)
    return assets



if __name__ == '__main__':
    operation, *args = sys.argv[1:]
    try:
        if operation == 'record':
            record(*args)
        elif operation == 'verify':
            print(json.dumps(verify(*args)))
        elif operation == 'missing':
            print('\n'.join(missing(*args)))
        elif operation == 'harbour-report':
            print(json.dumps(harbour_report(*args)))
        else:
            raise ValueError('Expected record, verify, missing or harbour-report.')
    except (AttributeError, KeyError, OSError, TypeError, ValueError) as error:
        raise SystemExit(f'Release verification failed: {error}')
