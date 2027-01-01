#!/usr/bin/env bash
# Native ARM64 build for GitHub Actions or the existing Sailfish builder on macOS.
set -Eeuo pipefail
trap 'printf "CI failed at line %s: %s\n" "$LINENO" "$BASH_COMMAND" >&2' ERR
cd "$(dirname "$0")/.."
root="$(pwd -P)"
local_build=false
profile=full
for argument in "$@"; do
    case "$argument" in
        --local) local_build=true ;;
        --harbour) profile=harbour ;;
        *) echo 'Usage: tools/ci-build.sh [--local] [--harbour]' >&2; exit 2 ;;
    esac
done
if ! "$local_build"; then test "$(uname -m)" = aarch64; fi
case "${DRIVEFISH_ENABLE_FUSE:-no}" in
    yes) drivefish_fuse=yes ;;
    no) drivefish_fuse=no ;;
    *) echo 'Set DRIVEFISH_ENABLE_FUSE to yes or no.' >&2; exit 2 ;;
esac
drivefish_fuse_api="${DRIVEFISH_FUSE_API:-auto}"
case "$drivefish_fuse_api" in
    auto|2|3) ;;
    *) echo 'Set DRIVEFISH_FUSE_API to auto, 2 or 3.' >&2; exit 2 ;;
esac
if [ "$profile" = harbour ] && [ "$drivefish_fuse" = yes ]; then
    echo 'Harbour candidates use folder mirrors. The optional FUSE package is a separate build.' >&2
    exit 2
fi
test -z "$(git status --porcelain)"
head="$(git rev-parse HEAD)"
source third_party/mega-sdk.lock
image_repo=ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64
image_digest=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008
image="$image_repo@$image_digest"
if "$local_build"; then
    image_id="$(docker image inspect --format '{{.Id}}' "$image_digest")"
    test "$image_id" = "$image_digest"
fi
transport="$root/third_party/patches/mega-sdk-strict-transport.patch"
version="$(cat VERSION)"
grep -Fxq "Release version \`$version\`" docs/FEATURE-TRACKER.md || {
    echo 'Update the feature tracker for this version before building.' >&2
    exit 1
}
release="$root/dist/ci-release"
if [ "$profile" = harbour ]; then release="$root/dist/harbour-candidate"; fi
lock="$root/dist/.native-build.lock"
mkdir -p "$root/dist"
mkdir "$lock" || { echo 'A native build already holds the checkout lock.' >&2; exit 1; }
work=
container=
cleanup() {
    rc=$?
    trap - EXIT
    if [ -n "$container" ]; then docker rm -f "$container" >/dev/null || true; fi
    if [ -n "$work" ]; then rm -rf -- "$work"; fi
    rmdir "$lock"
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
# A failed build must leave any previous verified release available for retry.
if [ -e "$release" ] || [ -L "$release" ]; then
    printf 'Reuse the existing %s or move it before rebuilding.\n' "$release" >&2
    exit 1
fi
work="$(mktemp -d "$root/dist/.native.XXXXXXXX")"
mkdir -p .deps/source-archives "$work/app" "$work/output" "$work/rpm" "$work/RPMS" "$work/release"
sdk="$work/mega-sdk"
git clone --depth 1 --branch "$MEGA_SDK_TAG" "$MEGA_SDK_URL" "$sdk"
test "$(git -C "$sdk" rev-parse HEAD)" = "$MEGA_SDK_COMMIT"
test "$(git -C "$sdk" rev-parse "$MEGA_SDK_TAG^{commit}")" = "$MEGA_SDK_COMMIT"
git -C "$sdk" submodule update --init --recursive
git -C "$sdk" submodule status --recursive > "$work/output/submodules.txt"
if grep -Eq '^[-+U]' "$work/output/submodules.txt"; then exit 1; fi
if [ ! -s "$work/output/submodules.txt" ]; then
    printf 'No submodules at the pinned SDK revision.\n' > "$work/output/submodules.txt"
fi
DRIVEFISH_SDK_SOURCE_DIR="$sdk" bash tools/review-auth-foundation.sh
if ! "$local_build"; then
    DRIVEFISH_SDK_SOURCE_DIR="$sdk" bash tools/check-drive-api.sh
fi
bash tools/test.sh
archive="$root/.deps/source-archives"
verify_archive() {
    python3 - "$1" "$2" <<'PYCODE'
import hashlib
import sys
with open(sys.argv[2], "rb") as handle:
    digest = hashlib.sha256()
    for chunk in iter(lambda: handle.read(1048576), b""):
        digest.update(chunk)
if digest.hexdigest() != sys.argv[1]:
    raise SystemExit(f"Checksum mismatch: {sys.argv[2]}")
print(f"Verified {sys.argv[2]}")
PYCODE
}
fetch() {
    local file="$1" hash="$2" url
    shift 2
    local cached="$archive/$file" download="$work/download-$file"
    if [ -f "$cached" ] && [ ! -L "$cached" ] && verify_archive "$hash" "$cached"; then return 0; fi
    for url in "$@"; do
        if curl -q --fail --silent --show-error --location --proto '=https' --proto-redir '=https' \
            --connect-timeout 15 --max-time 180 --retry 2 --output "$download" "$url" &&
           verify_archive "$hash" "$download"; then
            rm -f -- "$cached"
            mv -- "$download" "$cached"
            return 0
        fi
    done
    return 1
}
input_locks=(third_party/sdk-archives.lock third_party/image-codecs.lock)
if [ "$profile" = harbour ]; then input_locks+=(third_party/harbour-archives.lock third_party/pdf-reader.lock); fi
for inputs in "${input_locks[@]}"; do
    while read -r -a fields; do
        case "${fields[0]-}" in ''|\#*) continue ;; esac
        fetch "${fields[@]}"
    done < "$inputs"
done
git archive "$head" | tar -xf - -C "$work/app"
git -C "$sdk" apply "$transport"
test "$(git -C "$sdk" status --porcelain --untracked-files=all)" = "$(printf ' M src/posix/net.cpp\n?? src/posix/drivefish_tls_policy.h')"
if ! "$local_build"; then
    docker pull --platform linux/arm64 "$image"
    image_id="$(docker image inspect --format '{{.Id}}' "$image")"
    docker image inspect --format '{{range .RepoDigests}}{{println .}}{{end}}' "$image" | grep -Fx "$image"
fi
[[ "$image_id" =~ ^sha256:[a-f0-9]{64}$ ]]
printf 'Builder manifest: %s\nBuilder config: %s\n' "$image" "$image_id"
test "$(docker image inspect --format '{{.Os}}/{{.Architecture}}' "$image")" = linux/arm64
container="$(docker create --rm --pull=never --platform linux/arm64 --network bridge --entrypoint /bin/bash \
    -v "$sdk:/input/sdk:ro" -v "$archive:/input/archives:ro" \
    -v "$work/app:/input/app:ro" \
    "$image_id" -c 'exec sleep 2147483647')"
docker start "$container" >/dev/null
docker exec -e "STORAGEM_PROFILE=$profile" -e "DRIVEFISH_ENABLE_FUSE=$drivefish_fuse" -e "DRIVEFISH_FUSE_API=$drivefish_fuse_api" "$container" /bin/bash -c '
    set -euo pipefail
    mkdir -p /output
    zypper --non-interactive refresh
    zypper --non-interactive install --no-recommends cmake openssl-devel libcurl-devel sqlite-devel zlib-devel c-ares-devel "pkgconfig(icu-i18n)" "pkgconfig(icu-uc)"
    if [ "$STORAGEM_PROFILE" = full ]; then
        zypper --non-interactive install --no-recommends "pkgconfig(gstreamer-1.0)" \
            "pkgconfig(gstreamer-app-1.0)" "pkgconfig(gstreamer-video-1.0)"
    fi
    if [ "$DRIVEFISH_ENABLE_FUSE" = yes ]; then
        case "$DRIVEFISH_FUSE_API" in
            2) zypper --non-interactive install --no-recommends "pkgconfig(fuse)" ;;
            3) zypper --non-interactive install --no-recommends "pkgconfig(fuse3)" ;;
            auto) zypper --non-interactive install --no-recommends "pkgconfig(fuse3)" ||
                  zypper --non-interactive install --no-recommends "pkgconfig(fuse)" ;;
        esac
    fi
    rpm -qa --qf "%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n" | LC_ALL=C sort > /output/native-rpm-inventory.txt
    bash /input/app/tools/report-sailfish-security.sh > /output/platform-security.txt
'
docker network disconnect bridge "$container"
test "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0
docker exec -e "STORAGEM_PROFILE=$profile" -e "DRIVEFISH_ENABLE_FUSE=$drivefish_fuse" -e "DRIVEFISH_FUSE_API=$drivefish_fuse_api" \
    "$container" /bin/bash /input/app/tools/ci-sdk.sh
docker exec "$container" /bin/bash /input/app/tools/build-image-codecs.sh \
    /input/archives /drivefish-image-codec-build /output/image-codecs
if [ "$profile" = harbour ]; then
    docker exec "$container" /bin/bash /input/app/tools/build-pdf-reader.sh \
        /input/archives /drivefish-pdf-build /output/pdf-reader
fi
# Unpack on the host as the build user so the host can remove the staging tree.
docker exec "$container" tar -C /output -cf - . |
    tar --no-same-owner -xf - -C "$work/output"
docker rm -f "$container" >/dev/null
container=
stage="$work/harbour-storagem-$version"
cp -R "$work/app" "$stage"
test "$(git rev-parse HEAD)" = "$head"
python3 tools/ci-stage.py "$stage/sdk-artifacts" "$work/output" "$sdk" "$archive" "$image" "$image_id" "$profile"
if [ "$profile" = harbour ]; then
    { printf '%%global storagem_store 1\n'; cat "$stage/rpm/harbour-storagem.spec"; } > "$work/rpm/harbour-storagem.spec"
else
    cp "$stage/rpm/harbour-storagem.spec" "$work/rpm/"
fi
bash tools/package-rpm-inputs.sh "$stage" "$work/rpm"
docker run --rm --pull=never --platform linux/arm64 --entrypoint /bin/bash \
    -v "$work/rpm:/source/rpm:ro" -v "$work/RPMS:/source/RPMS" \
    "$image_id" -c 'umask 022; exec buildrpm -p -s harbour-storagem.spec'
rpms=()
while IFS= read -r rpm_path; do rpms+=("$rpm_path"); done < <(find "$work/RPMS" -type f -name "harbour-storagem-$version-*.aarch64.rpm")
test "${#rpms[@]}" = 1
rpm="${rpms[0]}"
raw_libraries=("$work/output/image-codecs/"*.so.*)
test "${#raw_libraries[@]}" = 1
test -f "${raw_libraries[0]}"
docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /bin/bash \
    -v "$rpm:/candidate.rpm:ro" -v "$work/app/tools/check-native-rpm.sh:/check-native-rpm.sh:ro" \
    "$image_id" /check-native-rpm.sh /candidate.rpm "$version" "$drivefish_fuse" "$drivefish_fuse_api" "${raw_libraries[0]##*/}" "$profile"

# Assemble the complete release before moving it into the publication directory.
pending="$work/release"
cp "$rpm" "$stage/sdk-artifacts/sdk-provenance.json" "$pending/"
release_source="storagem-$version-corresponding-source"
test "$(git rev-parse HEAD)" = "$head"
bash tools/package-release-source.sh "$sdk" "$archive" "$stage/sdk-artifacts/sdk-provenance.json" "$work/$release_source"
tar -czf "$pending/$release_source.tar.gz" -C "$work" "$release_source"
python3 tools/release_assets.py record "$pending" "$version" "$head" \
    "$drivefish_fuse" "$stage/docs/FEATURE-TRACKER.md" "$release_source.tar.gz" "$profile"
python3 tools/release_assets.py verify "$pending" "$version" "$head" "$profile" >/dev/null
cp "$work/output/platform-security.txt" "$root/dist/platform-security.txt"
mv -- "$pending" "$release"
echo 'Native RPM and release evidence verified.'
