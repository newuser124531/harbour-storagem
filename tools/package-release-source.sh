#!/usr/bin/env bash
# Stage the corresponding source for the exact RPM build.
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd -P)"
sdk="$1"
archives="$2"
provenance="$3"
dest="$4"
mkdir "$dest"
mkdir "$dest/archives"

git -C "$root" archive --format=tar.gz --prefix=drivefish/ --output="$dest/drivefish-source.tar.gz" HEAD
# The SDK checkout includes the transport patch and its new, untracked header.
# Read tracked files from the working tree to include modifications and submodule sources.
{
    git -C "$sdk" ls-files --recurse-submodules -z
    printf '%s\0' 'src/posix/drivefish_tls_policy.h'
} | tar -czf "$dest/mega-sdk-source.tar.gz" -C "$sdk" --null -T -
git -C "$sdk" submodule status --recursive > "$dest/sdk-submodules.txt"
cp "$provenance" "$dest/sdk-provenance.json"

python3 - "$archives" "$provenance" "$dest/archives" <<'PY'
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys

archives, manifest, output = map(Path, sys.argv[1:])
inputs = json.loads(manifest.read_text())
pins = dict(inputs['archive_sha256'])
pins.update({name: source['sha256'] for name, source in inputs['image_codecs']['sources'].items()})
for name, expected in sorted(pins.items()):
    if os.path.basename(name) != name or name.startswith('.'):
        raise SystemExit(f'Invalid source archive name: {name}')
    target = output / name
    shutil.copyfile(archives / name, target)
    digest = hashlib.sha256()
    with target.open('rb') as source:
        for block in iter(lambda: source.read(1024*1024), b''):
            digest.update(block)
    if digest.hexdigest() != expected:
        raise SystemExit(f'Checksum mismatch: {name}')
    print(f'Corresponding source verified: {name}')
PY
