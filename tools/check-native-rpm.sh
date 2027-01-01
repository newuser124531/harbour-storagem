#!/usr/bin/env bash
# Inspect the packaged RPM inside the pinned SDK with networking disabled.
set -euo pipefail
export LC_ALL=C
rpm="$1"
version="$2"
drivefish_fuse="$3"
drivefish_fuse_api="$4"
raw_library="$5"

metadata="$(rpm -qp --qf '%{NAME} %{VERSION} %{ARCH}' "$rpm")"
test "$metadata" = "harbour-storagem $version aarch64"
obsoletes="$(rpm -qp --obsoletes "$rpm")"
grep -Eq '^harbour-drivefishm[[:space:]]+<' <<< "$obsoletes"
grep -Eq '^harbour-drivefish-for-mega[[:space:]]+<' <<< "$obsoletes"
provides="$(rpm -qp --provides "$rpm")"
if grep -Eq '^harbour-megafish([[:space:]]|$)' <<< "$obsoletes"$'\n'"$provides"; then
    echo 'Newuser Storage M must install independently of the original MegaFish package.' >&2
    exit 1
fi
contents="$(rpm -qpl "$rpm")"
grep -Fxq "/usr/bin/harbour-drivefishm" <<< "$contents"
grep -Fxq "/usr/share/applications/harbour-drivefishm.desktop" <<< "$contents"
grep -Fxq "/usr/share/applications/harbour-drivefishm-sync.desktop" <<< "$contents"
grep -Fxq "/usr/lib/systemd/user/harbour-drivefishm-sync.service" <<< "$contents"
grep -Fxq "/usr/lib/systemd/user/harbour-drivefishm-sync.timer" <<< "$contents"
for size in 86 108 128 172; do
    grep -Fxq "/usr/share/icons/hicolor/${size}x${size}/apps/harbour-storagem.png" <<< "$contents"
done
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
for codec in drivefish-preview "$raw_library"; do
    grep -Fxq "/usr/libexec/harbour-drivefishm/image-codecs/$codec" <<< "$contents"
done
for notice in COPYRIGHT THIRD_PARTY_NOTICES.md qml/assets/lucide-LICENSE.txt \
    sdk-notices/image-codecs/LibRaw-COPYRIGHT sdk-notices/image-codecs/LibRaw-LICENSE.LGPL \
    sdk-notices/image-codecs/LibRaw-patches.sha256 sdk-notices/mega-sdk/LICENSE \
    sdk-notices/ci-build-evidence/platform-security.txt; do
    grep -Fxq "/usr/share/harbour-drivefishm/$notice" <<< "$contents"
done
licences="$(rpm -qp --licensefiles "$rpm")"
for licence in LICENSE MEGA-SDK-LICENSE; do
    if ! grep -Fxq -e "/usr/share/licenses/harbour-storagem-$version/$licence" \
            -e "/usr/share/licenses/harbour-storagem/$licence" <<< "$licences"; then
        echo "The RPM is missing the packaged licence: $licence." >&2
        exit 1
    fi
done
if grep -Ei '/lib(de265|heif|x265)[.]so([.]|$)' <<< "$contents"; then
    echo 'The RPM contains an unexpected HEVC decoder library.' >&2
    exit 1
fi
requires="$(rpm -qp --requires "$rpm")"
if grep -Ei '^lib(de265|heif|x265)[.]so' <<< "$requires"; then
    echo 'The RPM unexpectedly requires an HEVC decoder library.' >&2
    exit 1
fi
if [ "$drivefish_fuse" = no ]; then
    if grep -Ei '^libfuse([0-9]+)?[.]so([.()]|[[:space:]]|$)' <<< "$requires"; then
        echo 'Standard Newuser Storage M RPM unexpectedly requires the FUSE runtime.' >&2
        exit 1
    fi
    echo 'Standard RPM verified without FUSE runtime requirements.'
elif [ "$drivefish_fuse_api" = 2 ]; then
    grep -E '^libfuse[.]so[.]2([.(]|[[:space:]]|$)' <<< "$requires"
elif [ "$drivefish_fuse_api" = 3 ]; then
    grep -E '^libfuse3[.]so[.]' <<< "$requires"
fi
