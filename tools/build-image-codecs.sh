#!/usr/bin/env bash
# Build the isolated RAW decoder and retain its shared-library notices.
set -euo pipefail
export LC_ALL=C
source_root="$(cd "$(dirname "$0")/.." && pwd -P)"
archives="$(cd "$1" && pwd -P)"
mkdir -p "$2" "$3"
work="$(cd "$2" && pwd -P)"
output="$(cd "$3" && pwd -P)"
prefix="$work/prefix"
export TMPDIR="$work/tmp"
mkdir -p "$TMPDIR"

while read -r name digest url; do
    case "$name" in ''|\#*) continue ;; esac
    printf '%s  %s\n' "$digest" "$archives/$name" | sha256sum -c -
    tar --no-same-owner -xzf "$archives/$name" -C "$work"
done < "$source_root/third_party/image-codecs.lock"

flags='-O2 -fPIC -fstack-protector-strong -D_FORTIFY_SOURCE=2'
link_flags='-Wl,-z,relro,-z,now,-z,noexecstack'
(
    cd "$work/LibRaw-0.22.3"
    # Match the line endings of the upstream CRX source backport.
    sed -i 's/\r$//' src/decoders/crx.cpp
    for fix in "$source_root"/third_party/patches/libraw/*.patch; do
        GIT_CEILING_DIRECTORIES="$work" git apply --whitespace=nowarn "$fix"
    done
    CFLAGS="$flags" CXXFLAGS="$flags" LDFLAGS="$link_flags" \
        ./configure --prefix="$prefix" --libdir="$prefix/lib" --enable-shared --disable-static \
        --disable-openmp --disable-examples --disable-lcms --disable-jpeg --enable-zlib
    make -j2
    make install
)

c++ -std=c++20 $flags -fPIE -pie $link_flags -Wall -Wextra -Werror \
    -isystem "$prefix/include" -L"$prefix/lib" -Wl,-rpath,'$ORIGIN/../lib' \
    -Wl,-rpath-link,"$prefix/lib" "$source_root/image-preview/main.cpp" \
    -lraw_r -o "$output/drivefish-preview"
shared="$prefix/lib/libraw_r.so"
soname="$(readelf -d "$shared" | sed -n '/(SONAME)/s/.*\[\(.*\)\].*/\1/p')"
[[ "$soname" =~ ^libraw_r[.]so[.][0-9]+$ ]]
install -m 0755 "$shared" "$output/$soname"
for notice in COPYRIGHT LICENSE.LGPL LICENSE.CDDL; do
    install -D -m 0644 "$work/LibRaw-0.22.3/$notice" "$output/notices/LibRaw-$notice"
done
install -m 0644 "$source_root/third_party/image-codecs.lock" "$output/notices/sources.txt"
(
    cd "$source_root"
    sha256sum third_party/patches/libraw/*.patch
) > "$output/notices/LibRaw-patches.sha256"
