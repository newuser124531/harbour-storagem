#!/usr/bin/env bash
# Resume the exact retained MegaFish SDK experiment. No new downloads or RPMs.
set -euo pipefail
umask 077
cd "$HOME/Developer/megafish"
container=megafish-sdk-probe-verified-probe.KX1VS2
image=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008
sdk_commit=76771e3b2603bbe0d1b61d0e70861e345ae96af5
out="$PWD/.sdk-build/verified-probe.KX1VS2"
log="$PWD/logs/sdk-resume-$(date -u +%Y%m%d-%H%M%S).log"

test "$(docker inspect --type container --format '{{.Image}}' "$container")" = "$image"
test "$(cat "$out/container-name.txt")" = "$container"
test "$(cat "$out/builder-image-id.txt")" = "$image"
test "$(git -C .deps/mega-sdk rev-parse HEAD)" = "$sdk_commit"
test -z "$(git -C .deps/mega-sdk status --porcelain)"
# Ensure we are operating on the same dedicated diagnostic container.
test "$(docker inspect --format '{{.State.Running}}' "$container")" = false
finish() {
    status=$?
    trap - EXIT
    docker stop -t 2 "$container" >/dev/null 2>&1 || true
    printf '\nRetained container: %s\nBuild log: %s\nOutput: %s\nExit status: %s\n' "$container" "$log" "$out" "$status"
    exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
docker start "$container" >/dev/null
# A restarted container may be attached to the default bridge again.
if [ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" != 0 ]; then
    test "$(docker inspect --format '{{range $name, $network := .NetworkSettings.Networks}}{{$name}}{{end}}' "$container")" = bridge
    docker network disconnect bridge "$container"
fi
test "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0

docker exec -i "$container" /bin/bash -s <<'CONTAINER' 2>&1 | tee "$log"
set -euo pipefail
umask 022
work=/megafish-sdk-work
prefix="$work/prefix"
build="$work/mega-build"
probe="$work/sdk-probe"
sdk="$work/mega-sdk"
pc="$prefix/lib/pkgconfig/libcrypto++.pc"
header="$sdk/include/mega/transfer/ws/wsupload_internal.h"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib64/pkgconfig"
export CMAKE_PREFIX_PATH="$prefix"
export CFLAGS='-O2 -fPIC -march=armv8-a'
export CXXFLAGS='-O2 -fPIC -march=armv8-a'

# Verify the retained inputs and successful dependency builds. No installation.
cd /input/archives
sha256sum -c <<'CHECKSUMS'
4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c  cryptopp890.zip
adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  libsodium-1.0.22.tar.gz
cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64  libuv-v1.53.0.tar.gz
CHECKSUMS
test -f "$build/CMakeCache.txt"
test -f "$prefix/lib/libcryptopp.a"
test -f "$prefix/lib/libsodium.a"
test -f "$prefix/include/cryptopp/zlib.h"
test -f /usr/include/zlib.h
test -f "$header"
test -f "$pc"
grep -Fq 'All tests passed!' /output/cryptopp-validation.log
grep -Eq '^# PASS:[[:space:]]+101$' /output/libsodium-validation.log

echo '=== Original header resolution ==='
pkg-config --cflags 'libcrypto++'
# Record which header the original pkg-config flags cause GCC to load.
# Intentional word splitting: these are fixed, space-free compiler flags.
printf '#include <zlib.h>\n' | c++ $(pkg-config --cflags 'libcrypto++') \
    -H -E -x c++ - >/dev/null 2>/output/zlib-header-before.txt
head -n 4 /output/zlib-header-before.txt

echo '=== Correct Crypto++ include priority ==='
# Keep qualified Crypto++ includes and support bare Crypto++ headers only as
# a fallback after native system headers. Never let Crypto++ shadow zlib.h.
cp -n "$pc" "$pc.original" || true
sed -i 's@-I${includedir}/cryptopp@-idirafter${includedir}/cryptopp@' "$pc"
grep -Fx 'Cflags: -I${includedir} -idirafter${includedir}/cryptopp' "$pc"
pkg-config --cflags 'libcrypto++'
printf '#include <zlib.h>\n' | c++ $(pkg-config --cflags 'libcrypto++') \
    -H -E -x c++ - >/dev/null 2>/output/zlib-header-after.txt
head -n 4 /output/zlib-header-after.txt
grep -Fx '. /usr/include/zlib.h' /output/zlib-header-after.txt

echo '=== Real native zlib compile/link/runtime preflight ==='
cat > "$work/zlib-preflight.cpp" <<'CPP'
#include <cryptopp/zlib.h>
#include <zlib.h>
#include <iostream>
int main() {
    const Bytef data[] = "123456789";
    const auto crc = ::crc32(0, data, static_cast<uInt>(sizeof(data) - 1));
    if (crc != 0xcbf43926UL) return 1;
    std::cout << "Native zlib " << zlibVersion() << ": CRC32 PASS\n";
    return 0;
}
CPP
c++ -std=c++17 $(pkg-config --cflags 'libcrypto++' zlib) \
    "$work/zlib-preflight.cpp" -o "$work/zlib-preflight" \
    $(pkg-config --libs 'libcrypto++' zlib)
"$work/zlib-preflight"

# The pinned SDK uses zlib types in this header. If it does not directly
# include the header, make the dependency explicit in the disposable copy.
# Keep the original checkout untouched and record the exact change.
if ! grep -Eq '^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]zlib\.h[>"]' "$header"; then
    cmp "$header" /input/sdk/include/mega/transfer/ws/wsupload_internal.h
    { printf '#include <zlib.h>\n'; cat "$header"; } > "$header.megafish-tmp"
    mv "$header.megafish-tmp" "$header"
fi
if diff -u /input/sdk/include/mega/transfer/ws/wsupload_internal.h "$header" > /output/sdk-zlib-header.diff; then
    echo 'SDK source header unchanged.'
else
    test "$?" = 1
    cat /output/sdk-zlib-header.diff
fi

# Link native zlib directly to the SDK target, not merely to our test binary.
# Modify only the probe copy, after add_subdirectory has created SDKlib.
if ! grep -Fxq '# MegaFish explicit native zlib linkage' "$probe/CMakeLists.txt"; then
    cat >> "$probe/CMakeLists.txt" <<'CMAKE'

# MegaFish explicit native zlib linkage
find_package(ZLIB REQUIRED)
if(NOT TARGET SDKlib)
    message(FATAL_ERROR "Expected upstream SDKlib target")
endif()
target_link_libraries(SDKlib PRIVATE ZLIB::ZLIB)
CMAKE
fi
if diff -u /input/sdk-probe/CMakeLists.txt "$probe/CMakeLists.txt" > /output/sdk-probe-zlib.diff; then
    :
else
    test "$?" = 1
    cat /output/sdk-probe-zlib.diff
fi

echo '=== Reconfigure existing SDK build ==='
# Invalidate only Crypto++ pkg-config cache entries. CMake otherwise retains
# the old include flags even after correcting the .pc file.
cmake -S "$probe" -B "$build" -U '*cryptopp*' \
    -DMEGAFISH_SDK_SOURCE="$sdk" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
    -DUSE_FREEIMAGE:BOOL=OFF -DUSE_FFMPEG:BOOL=OFF \
    -DUSE_PDFIUM:BOOL=OFF -DUSE_READLINE:BOOL=OFF \
    -DENABLE_MEDIA_FILE_METADATA:BOOL=OFF -DUSE_OPENSSL:BOOL=ON \
    -DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON
cp "$build/CMakeCache.txt" /output/sdk-CMakeCache.txt
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE ENABLE_MEDIA_FILE_METADATA; do
    grep -Fx "$opt:BOOL=OFF" "$build/CMakeCache.txt"
done
grep -Fx 'USE_OPENSSL:BOOL=ON' "$build/CMakeCache.txt"
flags="$build/upstream/CMakeFiles/SDKlib.dir/flags.make"
test -f "$flags"
grep -E '^CXX_(INCLUDES|FLAGS)' "$flags"
grep -Fq -- "-idirafter$prefix/include/cryptopp" "$flags"
if grep -Eq -- "(^|[[:space:]])(-I|-isystem[[:space:]]+)$prefix/include/cryptopp([[:space:]]|$)" "$flags"; then
    echo 'BLOCKED: stale high-priority Crypto++ include directory' >&2
    exit 1
fi

echo '=== Resume MEGA SDK compilation and linking ==='
cmake --build "$build" --target megafish-sdk-probe --parallel 4
binary="$build/megafish-sdk-probe"
test -x "$binary"
echo '=== ELF architecture and runtime dependencies ==='
readelf -h "$binary"
LC_ALL=C readelf -h "$binary" | grep -Eq 'Machine:.*AArch64'
readelf -d "$binary"
export LD_LIBRARY_PATH="$prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
ldd "$binary" | tee /output/runtime-dependencies.txt
if grep -Fq 'not found' /output/runtime-dependencies.txt; then
    echo 'BLOCKED: unresolved runtime dependency' >&2
    exit 1
fi
echo '=== Offline SDK runtime test ==='
"$binary"
cp "$binary" /output/megafish-sdk-probe
sha256sum /output/megafish-sdk-probe > /output/sdk-probe.sha256
echo 'SDK COMPILE, LINK AND OFFLINE PROBE: PASS (container only)'
CONTAINER
