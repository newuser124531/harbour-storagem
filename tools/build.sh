#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
case "$VERSION" in 0.0.*) ;; *) fail 'Current versions use the native GitHub Actions release workflow.';; esac
require git
require python3
clean_source
choose_builder
bash tools/test.sh
bash tools/check-drive-api.sh
umask 077
mkdir -p logs dist
# Refuse concurrent builds: the cached RPM builder and output paths are shared.
lock="$ROOT/dist/.rpm-build.lock"
mkdir "$lock" || fail 'Build lock exists; check for another build before removing dist/.rpm-build.lock.'
started=0
container=''
cleanup() {
    local rc=$?
    trap - EXIT
    if [ "$started" = 1 ]; then
        if ! docker stop -t 2 "$container" >/dev/null; then
            echo "ERROR: could not stop cached RPM builder $container" >&2
            [ "$rc" != 0 ] || rc=1
        fi
    fi
    rmdir "$lock" || { [ "$rc" != 0 ] || rc=1; }
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
export COPYFILE_DISABLE=1
stamp="$(date -u +%Y%m%d-%H%M%S)"
# Invalidate old provenance; preserve previous output. Build only committed source.
rm -f dist/latest-rpm.txt dist/build-info.json dist/sdk-provenance.json
if [ -L RPMS ]; then fail 'RPMS is a symlink; move it aside manually before building.'; fi
if [ -e RPMS ]; then
    [ -d RPMS ] || fail 'RPMS exists but is not a directory.'
    mv RPMS "dist/previous-rpms-${stamp}-$$"
fi
mkdir RPMS
stage="$(mktemp -d "$ROOT/dist/docker-build.XXXXXXXX")"
mkdir -p "$stage/rpm"
cp rpm/harbour-drivefish-for-mega.spec "$stage/rpm/"
# Build UI from committed source; include only the exact previously qualified
# local SDK worker artifact, never a new download or arbitrary precompiled binary.
source_dir="$stage/harbour-drivefish-for-mega-${VERSION}"
git archive --format=tar --prefix="harbour-drivefish-for-mega-${VERSION}/" HEAD | tar -xf - -C "$stage"
python3 tools/stage_sdk_probe.py "$source_dir/sdk-artifacts" "$IMAGE_ID"
bash tools/package-rpm-inputs.sh "$source_dir" "$stage/rpm"
# Keep the original source tree and SDK workspace unchanged.
log="logs/docker-build-${VERSION}-${stamp}.log"
printf 'Builder image ID: %s\n' "$IMAGE_ID" | tee "$log"
if [ "${MEGAFISH_EPHEMERAL_BUILDER:-0}" = 1 ]; then
    # Supported fallback: same corrected input modes, original one-shot builder.
    docker run --rm --platform linux/arm64 \
        -v "$stage/rpm:/source/rpm:ro" \
        -v "$ROOT/RPMS:/source/RPMS" \
        "$IMAGE_ID" /bin/bash -c 'umask 022; exec buildrpm -p -s harbour-drivefish-for-mega.spec' 2>&1 | tee -a "$log"
else
    # Dedicated, stopped-between-builds RPM cache. No host checkout, SDK cache,
    # credentials, Docker socket or other host path is mounted in this container.
    # Keep installed build dependencies; clear old package inputs and outputs.
    key="$(python3 -c 'import hashlib,sys;print(hashlib.sha256(sys.argv[1].encode()).hexdigest()[:16])' "$(pwd -P)")"
    container="megafish-rpm-builder-${key}-${IMAGE_ID#sha256:}"
    container="${container:0:75}"
    role='org.megafish.rpm-cache-v1'
    if ! docker container inspect "$container" >/dev/null 2>&1; then
        docker create --platform linux/arm64 --name "$container" \
            --label "org.megafish.role=$role" --label "org.megafish.checkout=$key" \
            --entrypoint /bin/bash "$IMAGE_ID" -c 'exec sleep 2147483647' >/dev/null
    fi
    identity="$(docker container inspect --format '{{.Image}} {{index .Config.Labels "org.megafish.role"}} {{index .Config.Labels "org.megafish.checkout"}} {{.HostConfig.Privileged}} {{len .HostConfig.Binds}} {{.State.Running}}' "$container")"
    [ "$identity" = "$IMAGE_ID $role $key false 0 false" ] || fail 'Unexpected or already running RPM cache container; refusing reuse.'
    printf 'Retained RPM builder: %s\n' "$container" | tee -a "$log"
    docker start "$container" >/dev/null
    started=1
    docker exec -u 0:0 "$container" /bin/bash -c '
        set -euo pipefail
        test "$(id -u)" = 0
        test ! -L /source
        test ! -L /builder
        rm -rf /source/rpm /source/RPMS /builder/rpmbuild
        install -d -m 0755 /source /source/rpm /source/RPMS
    '
    docker cp "$stage/rpm/." "$container:/source/rpm/"
    # Check the exact files from the same unprivileged account as rpmbuild.
    docker exec -i -u 0:0 "$container" /bin/bash -s <<'PREFLIGHT' 2>&1 | tee -a "$log"
set -euo pipefail
set -- /source/rpm/*.tar.bz2
test "$#" = 1 && test -f "$1"
su builder -c 'test -r /source/rpm/harbour-drivefish-for-mega.spec && for f in /source/rpm/*.tar.bz2; do test -r "$f" || exit 1; done'
echo "RPM INPUT PERMISSIONS: PASS (builder user)"
PREFLIGHT
    docker exec -u 0:0 "$container" /bin/bash -c 'umask 022; exec buildrpm -p -s harbour-drivefish-for-mega.spec' 2>&1 | tee -a "$log"
    docker cp "$container:/source/RPMS/." "$ROOT/RPMS/"
    docker exec -u 0:0 "$container" rpm -qa --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n' | LC_ALL=C sort > "$stage/builder-rpm-inventory.txt"
fi
clean_source
# Record staged SDK input provenance alongside the RPM. No host paths or raw logs.
cp "$source_dir/sdk-artifacts/sdk-provenance.json" dist/sdk-provenance.json
rpm="$(python3 tools/release_meta.py record "$TARGET")"
printf '\nBuilt: %s\nProvenance: dist/build-info.json\nLog: %s\nNext: tools/publish-private.sh --device-test\n' "$rpm" "$log"
