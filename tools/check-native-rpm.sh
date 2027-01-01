#!/usr/bin/env bash
# Inspect the packaged RPM inside the pinned SDK with networking disabled.
set -euo pipefail
export LC_ALL=C
rpm="$1"
version="$2"
drivefish_fuse="$3"
drivefish_fuse_api="$4"
raw_library="$5"
profile="${6:-full}"

metadata="$(rpm -qp --qf '%{NAME} %{VERSION} %{ARCH}' "$rpm")"
test "$metadata" = "harbour-storagem $version aarch64"
obsoletes="$(rpm -qp --obsoletes "$rpm")"
provides="$(rpm -qp --provides "$rpm")"
if grep -Eq '^harbour-(megafish|drivefishm|drivefish-for-mega)([[:space:]]|$)' <<< "$obsoletes"$'\n'"$provides"; then
    echo 'Newuser Storage M must install independently of the old packages.' >&2
    exit 1
fi
contents="$(rpm -qpl "$rpm")"
grep -Fxq "/usr/bin/harbour-storagem" <<< "$contents"
grep -Fxq "/usr/share/applications/harbour-storagem.desktop" <<< "$contents"
if [ "$profile" = harbour ]; then
    if grep -Eq '^(/etc/sailjail/|/usr/libexec/|/usr/lib/systemd/)|(-(sync\.desktop|media-worker)|/(GalleryViewport|GalleryPhotoEditor|PdfViewport|IsolatedPlayback)\.qml)$' <<< "$contents"; then
        echo 'Harbour candidate contains a full-profile integration.' >&2
        exit 1
    fi
    grep -Fxq '/usr/share/harbour-storagem/qml/viewers/QtPlayback.qml' <<< "$contents"
    grep -Fxq '/usr/share/harbour-storagem/qml/viewers/PhotoEditor.qml' <<< "$contents"
else
    grep -Fxq "/usr/share/applications/harbour-storagem-sync.desktop" <<< "$contents"
    grep -Fxq "/usr/lib/systemd/user/harbour-storagem-sync.service" <<< "$contents"
    grep -Fxq "/usr/lib/systemd/user/harbour-storagem-sync.timer" <<< "$contents"
    grep -Fxq "/usr/share/harbour-storagem/libexec/drivefish-media-worker" <<< "$contents"
fi
for size in 86 108 128 172; do
    grep -Fxq "/usr/share/icons/hicolor/${size}x${size}/apps/harbour-storagem.png" <<< "$contents"
done
if grep -Eq '/(harbour-megafish|harbour-drivefishm|harbour-drivefish-for-mega)([./-]|$)' <<< "$contents"; then
    echo 'The RPM contains files under a previous package identity.' >&2
    exit 1
fi
grep -Fxq "/usr/share/harbour-storagem/libexec/drivefish-live-worker" <<< "$contents"
if grep -Eq '/(AccountPage\.qml|DiagnosticsPage\.qml|drivefish-sdk-check|megafish-[^/]*)$' <<< "$contents"; then
    echo 'The RPM contains retired helpers or pages.' >&2
    exit 1
fi
grep -Fxq "/usr/share/harbour-storagem/libexec/drivefish-preview" <<< "$contents"
grep -Fxq "/usr/share/harbour-storagem/lib/$raw_library" <<< "$contents"
for notice in COPYRIGHT THIRD_PARTY_NOTICES.md qml/assets/lucide-LICENSE.txt \
    sdk-notices/image-codecs/LibRaw-COPYRIGHT sdk-notices/image-codecs/LibRaw-LICENSE.LGPL \
    sdk-notices/image-codecs/LibRaw-patches.sha256 sdk-notices/mega-sdk/LICENSE \
    sdk-notices/ci-build-evidence/platform-security.txt; do
    grep -Fxq "/usr/share/harbour-storagem/$notice" <<< "$contents"
done
licences="$(rpm -qp --licensefiles "$rpm")"
if [ "$profile" = harbour ]; then
    grep -Fxq "/usr/share/harbour-storagem/LICENSE" <<< "$contents"
else
for licence in LICENSE MEGA-SDK-LICENSE; do
    if ! grep -Fxq -e "/usr/share/licenses/harbour-storagem-$version/$licence" \
            -e "/usr/share/licenses/harbour-storagem/$licence" <<< "$licences"; then
        echo "The RPM is missing the packaged licence: $licence." >&2
        exit 1
    fi
done
fi
if grep -Ei '/lib(de265|heif|x265)[.]so([.]|$)' <<< "$contents"; then
    echo 'The RPM contains an unexpected HEVC decoder library.' >&2
    exit 1
fi
requires="$(rpm -qp --requires "$rpm")"
if [ "$profile" = harbour ] &&
    grep -Eiq '^lib(gst|icu|cares)|^declarative-transferengine|^qt5-qtmultimedia-plugin-mediaservice-gstmediaplayer' <<< "$requires"; then
    echo 'Harbour candidate contains a direct platform integration dependency.' >&2
    exit 1
fi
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
