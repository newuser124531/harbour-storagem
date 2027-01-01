#!/usr/bin/env bash
# Build just the PDF reader with its pinned codecs and fonts.
set -euo pipefail
archive_dir="$1"
work="$2"
output="$3"
root="$(cd "$(dirname "$0")/.." && pwd)"
read -r archive sha256 _ < "$root/third_party/pdf-reader.lock"

mkdir -p "$work" "$output"
printf '%s  %s\n' "$sha256" "$archive_dir/$archive" | sha256sum -c -
tar -xzf "$archive_dir/$archive" --strip-components=1 -C "$work"
make -C "$work" -j 2 libs build=small OUT=build/pdf-only \
    shared=no USE_SYSTEM_LIBS=no HAVE_X11=no HAVE_GLUT=no HAVE_LIBCRYPTO=no \
    HAVE_LIBDL=no HAVE_CURL=no USE_SYSTEM_CURL=no \
    mujs=no html=no xps=no svg=no extract=no tesseract=no barcode=no \
    archive=no brotli=no tofu_cjk_ext=yes \
    XCFLAGS='-fPIC -fstack-protector-strong -D_FORTIFY_SOURCE=2 -DFZ_ENABLE_CBZ=0 -DFZ_ENABLE_IMG=0 -DFZ_ENABLE_HYPHEN=0'
install -m 0644 "$work/build/pdf-only/libmupdf.a" \
    "$work/build/pdf-only/libmupdf-third.a" "$output/"
cp -R "$work/include" "$output/"
