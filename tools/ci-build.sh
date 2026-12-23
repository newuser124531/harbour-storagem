#!/usr/bin/env bash
# Native ARM64 build for GitHub Actions or the existing Sailfish builder on macOS.
set -Eeuo pipefail
trap 'printf "CI failed at line %s: %s\n" "$LINENO" "$BASH_COMMAND" >&2' ERR
cd "$(dirname "$0")/.."
root="$(pwd -P)"
local_build=false
case "${1-}" in
    '') test "$(uname -m)" = aarch64 ;;
    --local) local_build=true ;;
    *) echo 'Usage: tools/ci-build.sh [--local]' >&2; exit 2 ;;
esac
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
test -z "$(git status --porcelain)"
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
work="$(mktemp -d "$root/dist-ci.XXXXXXXX")"
container=
cleanup() {
    rc=$?
    trap - EXIT
    if [ -n "$container" ]; then docker rm -f "$container" >/dev/null || true; fi
    rm -rf -- "$work"
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
mkdir -p .deps/source-archives "$work/app" "$work/output" "$work/rpm" "$root/dist/ci-release" "$root/RPMS"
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
    local file="$1" hash="$2"
    shift 2
    if [ -f "$archive/$file" ] && verify_archive "$hash" "$archive/$file"; then return 0; fi
    for url in "$@"; do
        if curl -q --fail --silent --show-error --location --proto '=https' --proto-redir '=https' --connect-timeout 15 --max-time 180 --retry 2 --output "$archive/$file" "$url" &&
           verify_archive "$hash" "$archive/$file"; then return 0; fi
        rm -f "$archive/$file"
    done
    return 1
}
fetch cryptopp890.zip 4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c \
    https://distfiles-cdn-origin.gentoo.org/distfiles/97/cryptopp890.zip \
    https://distfiles.macports.org/libcryptopp/cryptopp890.zip \
    https://cryptopp.com/cryptopp890.zip
fetch libsodium-1.0.22.tar.gz adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349 \
    https://github.com/jedisct1/libsodium/releases/download/1.0.22-RELEASE/libsodium-1.0.22.tar.gz \
    https://download.libsodium.org/libsodium/releases/libsodium-1.0.22.tar.gz
# libuv is not linked in this configuration; retain the reviewed source archive
# for continuity with the established third-party notice inventory.
fetch libuv-v1.53.0.tar.gz cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64 \
    https://dist.libuv.org/dist/v1.53.0/libuv-v1.53.0.tar.gz
while read -r name digest url; do
    case "$name" in ''|\#*) continue ;; esac
    fetch "$name" "$digest" "$url"
done < third_party/image-codecs.lock
git archive HEAD | tar -xf - -C "$work/app"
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
docker exec -e "DRIVEFISH_ENABLE_FUSE=$drivefish_fuse" -e "DRIVEFISH_FUSE_API=$drivefish_fuse_api" "$container" /bin/bash -c '
    set -euo pipefail
    mkdir -p /output
    zypper --non-interactive refresh
    zypper --non-interactive install --no-recommends cmake openssl-devel libcurl-devel sqlite-devel zlib-devel c-ares-devel "pkgconfig(icu-i18n)" "pkgconfig(icu-uc)"
    zypper --non-interactive install --no-recommends "pkgconfig(gstreamer-1.0)" \
        "pkgconfig(gstreamer-app-1.0)" "pkgconfig(gstreamer-video-1.0)"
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
docker exec -e "DRIVEFISH_ENABLE_FUSE=$drivefish_fuse" -e "DRIVEFISH_FUSE_API=$drivefish_fuse_api" \
    "$container" /bin/bash /input/app/tools/ci-sdk.sh
docker exec "$container" /bin/bash /input/app/tools/build-image-codecs.sh \
    /input/archives /drivefish-image-codec-build /output/image-codecs
# Unpack on the host as the build user so the host can remove the staging tree.
docker exec "$container" tar -C /output -cf - . |
    tar --no-same-owner -xf - -C "$work/output"
docker rm -f "$container" >/dev/null
container=
stage="$work/harbour-drivefishm-$version"
mkdir "$stage"
git archive HEAD | tar -xf - -C "$stage"
python3 tools/ci-stage.py "$stage/sdk-artifacts" "$work/output" "$sdk" "$archive" "$image" "$image_id"
cp rpm/harbour-drivefishm.spec "$work/rpm/"
bash tools/package-rpm-inputs.sh "$stage" "$work/rpm"
docker run --rm --pull=never --platform linux/arm64 --entrypoint /bin/bash \
    -v "$work/rpm:/source/rpm:ro" -v "$root/RPMS:/source/RPMS" \
    "$image_id" -c 'umask 022; exec buildrpm -p -s harbour-drivefishm.spec'
rpms=()
while IFS= read -r rpm_path; do rpms+=("$rpm_path"); done < <(find RPMS -type f -name "harbour-drivefishm-$version-*.aarch64.rpm")
test "${#rpms[@]}" = 1
rpm="$root/${rpms[0]}"
metadata="$(docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /usr/bin/rpm -v "$rpm:/candidate.rpm:ro" "$image_id" -qp --qf '%{NAME} %{VERSION} %{ARCH}' /candidate.rpm)"
test "$metadata" = "harbour-drivefishm $version aarch64"
obsoletes="$(docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /usr/bin/rpm \
    -v "$rpm:/candidate.rpm:ro" "$image_id" -qp --obsoletes /candidate.rpm)"
grep -Eq '^harbour-drivefish-for-mega[[:space:]]+<' <<< "$obsoletes"
provides="$(docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /usr/bin/rpm \
    -v "$rpm:/candidate.rpm:ro" "$image_id" -qp --provides /candidate.rpm)"
if grep -Eq '^harbour-megafish([[:space:]]|$)' <<< "$obsoletes"$'\n'"$provides"; then
    echo 'DriveFish M must install independently of the original MegaFish package.' >&2
    exit 1
fi
contents="$(docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /usr/bin/rpm \
    -v "$rpm:/candidate.rpm:ro" "$image_id" -qpl /candidate.rpm)"
grep -Fxq "/usr/bin/harbour-drivefishm" <<< "$contents"
grep -Fxq "/usr/share/applications/harbour-drivefishm.desktop" <<< "$contents"
grep -Fxq "/usr/share/applications/harbour-drivefishm-sync.desktop" <<< "$contents"
grep -Fxq "/usr/lib/systemd/user/harbour-drivefishm-sync.service" <<< "$contents"
grep -Fxq "/usr/lib/systemd/user/harbour-drivefishm-sync.timer" <<< "$contents"
if grep -Eq '/(harbour-megafish|harbour-drivefish-for-mega)([./-]|$)' <<< "$contents"; then
    echo 'The RPM contains files under a previous package identity.' >&2
    exit 1
fi
for helper in drivefish-live-worker drivefish-media-worker; do
    grep -Fxq "/usr/libexec/harbour-drivefishm/$helper" <<< "$contents"
done
if grep -Eq '/(AccountPage\.qml|DiagnosticsPage\.qml|drivefish-sdk-check|megafish-[^/]*)$' <<< "$contents"; then
    echo 'The RPM contains retired helpers or pages.' >&2
    exit 1
fi
for codec in "$work/output/image-codecs/drivefish-preview" "$work/output/image-codecs/"*.so.*; do
    test -f "$codec"
    grep -Fxq "/usr/libexec/harbour-drivefishm/image-codecs/${codec##*/}" <<< "$contents"
done
for notice in COPYRIGHT THIRD_PARTY_NOTICES.md qml/assets/lucide-LICENSE.txt \
    sdk-notices/image-codecs/LibRaw-COPYRIGHT sdk-notices/image-codecs/LibRaw-LICENSE.LGPL \
    sdk-notices/image-codecs/LibRaw-patches.sha256 sdk-notices/mega-sdk/LICENSE \
    sdk-notices/ci-build-evidence/platform-security.txt; do
    grep -Fxq "/usr/share/harbour-drivefishm/$notice" <<< "$contents"
done
licences="$(docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /usr/bin/rpm \
    -v "$rpm:/candidate.rpm:ro" "$image_id" -qp --licensefiles /candidate.rpm)"
for licence in LICENSE MEGA-SDK-LICENSE; do
    if ! grep -Fxq -e "/usr/share/licenses/harbour-drivefishm-$version/$licence" \
            -e "/usr/share/licenses/harbour-drivefishm/$licence" <<< "$licences"; then
        echo "The RPM is missing the packaged licence: $licence." >&2
        exit 1
    fi
done
if grep -Ei '/lib(de265|heif|x265)[.]so([.]|$)' <<< "$contents"; then
    echo 'The RPM contains an unexpected HEVC decoder library.' >&2
    exit 1
fi
requires="$(docker run --rm --pull=never --network none --platform linux/arm64 --entrypoint /usr/bin/rpm \
    -v "$rpm:/candidate.rpm:ro" "$image_id" -qp --requires /candidate.rpm)"
if grep -Ei '^lib(de265|heif|x265)[.]so' <<< "$requires"; then
    echo 'The RPM unexpectedly requires an HEVC decoder library.' >&2
    exit 1
fi
if [ "$drivefish_fuse" = no ]; then
    if grep -Ei '^libfuse([0-9]+)?[.]so([.()]|[[:space:]]|$)' <<< "$requires"; then
        echo 'Standard DriveFish M RPM unexpectedly requires the FUSE runtime.' >&2
        exit 1
    fi
    echo 'Standard RPM verified without FUSE runtime requirements.'
elif [ "$drivefish_fuse_api" = 2 ]; then
    grep -E '^libfuse[.]so[.]2([.(]|[[:space:]]|$)' <<< "$requires"
elif [ "$drivefish_fuse_api" = 3 ]; then
    grep -E '^libfuse3[.]so[.]' <<< "$requires"
fi
release="$root/dist/ci-release"
cp "$rpm" "$release/"
cp "$stage/sdk-artifacts/sdk-provenance.json" "$release/"
cp "$work/output/platform-security.txt" "$root/dist/platform-security.txt"
release_source="drivefishm-$version-corresponding-source"
bash tools/package-release-source.sh "$sdk" "$archive" "$stage/sdk-artifacts/sdk-provenance.json" "$work/$release_source"
tar -czf "$release/$release_source.tar.gz" -C "$work" "$release_source"
python3 tools/release_assets.py record "$release" "$version" "$(git rev-parse HEAD)" \
    "$drivefish_fuse" "$stage/docs/FEATURE-TRACKER.md" "$release_source.tar.gz"
echo 'Native RPM and release evidence verified.'
