#!/usr/bin/env bash
# Stage an explicitly requested private draft from verified native build artefacts.
set -euo pipefail
[ "$#" -eq 1 ] && [ "$1" = --draft ] || { echo "Use --draft to stage a private release." >&2; exit 2; }
cd "$(dirname "$0")/.."
repo=newuser124531/drivefish-for-mega
[ "$(gh api repos/$repo --jq .private)" = true ] || { echo "Repository is not verified private." >&2; exit 1; }
head="$(git rev-parse HEAD)"
test "$(gh api repos/$repo/git/ref/heads/main --jq .object.sha)" = "$head"
version="$(cat VERSION)"
tag="v$version"
dir=dist/ci-release
python3 - "$dir" "$version" "$head" <<'PY'
import hashlib
import json
import pathlib
import sys

out = pathlib.Path(sys.argv[1])
version, head = sys.argv[2:]
info = json.loads((out / 'build-info.json').read_text())
rpm, = out.glob('*.rpm')
source = out / f'drivefish-for-mega-{version}-corresponding-source.tar.gz'
tracker = out / f'drivefish-for-mega-{version}-feature-tracker.md'

def digest(path):
    value = hashlib.sha256()
    with path.open('rb') as file:
        for block in iter(lambda: file.read(1024 * 1024), b''):
            value.update(block)
    return value.hexdigest()

assert info['version'] == version and info['commit'] == head
assert info['rpm'] == rpm.name and info['corresponding_source'] == source.name
assert rpm.name.startswith(f'harbour-drivefish-for-mega-{version}-') and rpm.name.endswith('.aarch64.rpm')
for path, key in ((rpm, 'sha256'), (source, 'corresponding_source_sha256')):
    assert info[key] == digest(path)
    assert (out / (path.name + '.sha256')).read_text() == f'{info[key]}  {path.name}\n'
assert info['sdk_provenance_sha256'] == digest(out / 'sdk-provenance.json')
assert info['feature_tracker_sha256'] == digest(tracker)
assert tracker.read_bytes() == pathlib.Path('docs/MegaFish-feature-tracker.md').read_bytes()
assert f'Release version `{version}`'.encode() in tracker.read_bytes().splitlines()
assert len(list(out.iterdir())) == 7
PY
if gh release view "$tag" --repo "$repo" >/dev/null 2>&1; then
    echo "Release $tag already exists. Preserving it." >&2
    exit 1
fi
[ "$(gh api repos/$repo --jq .private)" = true ] || { echo "Repository is not verified private." >&2; exit 1; }
gh release create "$tag" --repo "$repo" --target "$head" --draft --prerelease \
    --title "DriveFish for MEGA $version" --notes-file "docs/RELEASE-$version.md" "$dir"/*
