#!/usr/bin/env bash
# Build the isolated image decoder and retain the corresponding shared-library notices.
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
cmake_common=(-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_LIBDIR=lib
    "-DCMAKE_INSTALL_PREFIX=$prefix" "-DCMAKE_PREFIX_PATH=$prefix"
    "-DCMAKE_C_FLAGS=$flags" "-DCMAKE_CXX_FLAGS=$flags"
    "-DCMAKE_SHARED_LINKER_FLAGS=$link_flags" '-DCMAKE_INSTALL_RPATH=$ORIGIN'
    -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DBUILD_SHARED_LIBS=ON)
cmake -S "$work/libde265-1.1.3" -B "$work/de265-build" "${cmake_common[@]}" \
    -DENABLE_SDL=OFF -DENABLE_ENCODER=OFF -DENABLE_SIMD=OFF
cmake --build "$work/de265-build" --parallel 2
cmake --install "$work/de265-build"
cmake -S "$work/libheif-1.23.7" -B "$work/heif-build" "${cmake_common[@]}" \
    -DWITH_LIBDE265=ON -DWITH_X265=OFF -DWITH_X264=OFF -DWITH_OpenH264_DECODER=OFF \
    -DWITH_AOM_DECODER=OFF -DWITH_AOM_ENCODER=OFF -DWITH_LIBSHARPYUV=OFF \
    -DENABLE_PLUGIN_LOADING=OFF -DENABLE_PARALLEL_TILE_DECODING=OFF \
    -DWITH_EXAMPLES=OFF -DWITH_GDK_PIXBUF=OFF -DBUILD_TESTING=OFF -DBUILD_DOCUMENTATION=OFF
grep -Eq "^LIBDE265_LIBRARY:FILEPATH=$prefix/lib/libde265[.]so$" "$work/heif-build/CMakeCache.txt"
cmake --build "$work/heif-build" --parallel 2
cmake --install "$work/heif-build"
(
    cd "$work/LibRaw-0.22.3"
    CFLAGS="$flags" CXXFLAGS="$flags" LDFLAGS="$link_flags" \
        ./configure --prefix="$prefix" --libdir="$prefix/lib" --enable-shared --disable-static \
        --disable-openmp --disable-examples --disable-lcms --disable-jpeg --enable-zlib
    make -j2
    make install
)

c++ -std=c++20 $flags -fPIE -pie $link_flags -Wall -Wextra -Werror \
    -isystem "$prefix/include" -L"$prefix/lib" -Wl,-rpath,'$ORIGIN' \
    -Wl,-rpath-link,"$prefix/lib" "$source_root/image-preview/main.cpp" \
    -lheif -lraw_r -o "$output/drivefish-preview"
for library in libde265 libheif libraw_r; do
    shared="$prefix/lib/$library.so"
    soname="$(readelf -d "$shared" | sed -n '/(SONAME)/s/.*\[\(.*\)\].*/\1/p')"
    [[ "$soname" =~ ^${library}[.]so[.][0-9]+$ ]]
    install -m 0755 "$shared" "$output/$soname"
done
install -D -m 0644 "$work/libde265-1.1.3/COPYING" "$output/notices/libde265-COPYING"
install -D -m 0644 "$work/libheif-1.23.7/COPYING" "$output/notices/libheif-COPYING"
for notice in COPYRIGHT LICENSE.LGPL LICENSE.CDDL; do
    install -D -m 0644 "$work/LibRaw-0.22.3/$notice" "$output/notices/LibRaw-$notice"
done
install -m 0644 "$source_root/third_party/image-codecs.lock" "$output/notices/sources.txt"
