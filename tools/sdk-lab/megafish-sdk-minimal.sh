#!/usr/bin/env bash
# MegaFish 0.0.1.2: minimal offline SDK probe with retained Docker workspace.
set -euo pipefail
umask 077
cd "$HOME/Developer/megafish"
root="$PWD"
sdk="$root/.deps/mega-sdk"
cache="$root/.deps/source-archives"
mkdir -p "$cache" "$root/.sdk-build" "$root/logs"

# Reuse the existing local image selection and the original pinned SDK.
source "$root/tools/common.sh"
choose_builder
# Do not silently change the builder used by the previous diagnostic runs.
test "$IMAGE_ID" = sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008
test "$(git -C "$sdk" rev-parse HEAD)" = 76771e3b2603bbe0d1b61d0e70861e345ae96af5
test -z "$(git -C "$sdk" status --porcelain)"
test -f "$root/sdk-probe/CMakeLists.txt"

check_hash() {
    local file="$1" expected="$2"
    test -f "$file" && test "$(shasum -a 256 "$file" | awk '{print $1}')" = "$expected"
}

fetch() {
    local file="$1" expected="$2" url tmp
    shift 2
    if check_hash "$cache/$file" "$expected"; then
        echo "Verified cached archive: $file"
        return 0
    fi
    tmp="$(mktemp "$cache/.download.XXXXXX")"
    for url in "$@"; do
        echo "Fetching $file from $url"
        if curl -q --fail --silent --show-error --location \
            --proto '=https' --proto-redir '=https' \
            --connect-timeout 10 --max-time 120 --retry 1 \
            --output "$tmp" "$url"; then
            if check_hash "$tmp" "$expected"; then
                mv -f "$tmp" "$cache/$file"
                echo "SHA-256 PASS: $file"
                return 0
            fi
            echo "REJECTED: SHA-256 mismatch for $url" >&2
        fi
    done
    rm -f "$tmp"
    echo "BLOCKED: no verified archive for $file" >&2
    return 1
}

# Mirrors must deliver the byte-identical original release archive.
fetch cryptopp890.zip \
    4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c \
    https://distfiles-cdn-origin.gentoo.org/distfiles/97/cryptopp890.zip \
    https://distfiles.macports.org/libcryptopp/cryptopp890.zip \
    https://cryptopp.com/cryptopp890.zip

fetch libsodium-1.0.22.tar.gz \
    adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349 \
    https://github.com/jedisct1/libsodium/releases/download/1.0.22-RELEASE/libsodium-1.0.22.tar.gz \
    https://download.libsodium.org/libsodium/releases/libsodium-1.0.22.tar.gz

fetch libuv-v1.53.0.tar.gz \
    cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64 \
    https://dist.libuv.org/dist/v1.53.0/libuv-v1.53.0.tar.gz

out="$(mktemp -d "$root/.sdk-build/verified-probe.XXXXXX")"
log="$root/logs/sdk-verified-probe-$(date -u +%Y%m%d-%H%M%S).log"
# A fresh container is retained (stopped) even if CMake or compilation fails.
# A unique name avoids modifying any existing builder or application container.
container="megafish-sdk-probe-$(basename "$out")"
created=0
finish() {
    status=$?
    trap - EXIT
    if [ "$created" = 1 ]; then
        docker stop -t 2 "$container" >/dev/null 2>&1 || true
        printf '\nRetained diagnostic container: %s\n' "$container"
    fi
    printf 'Build log: %s\nOutput: %s\nExit status: %s\n' "$log" "$out" "$status"
    exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM

docker create --name "$container" \
    --platform linux/arm64 --network bridge --entrypoint /bin/bash \
    -v "$sdk:/input/sdk:ro" \
    -v "$root/sdk-probe:/input/sdk-probe:ro" \
    -v "$cache:/input/archives:ro" \
    -v "$out:/output" \
    "$IMAGE_ID" -c 'while :; do sleep 3600; done' >/dev/null
created=1
printf '%s\n' "$container" > "$out/container-name.txt"
printf '%s\n' "$IMAGE_ID" > "$out/builder-image-id.txt"
docker start "$container" >/dev/null

# Only repository provisioning requires container networking.
docker exec -i "$container" /bin/bash -s <<'PROVISION' 2>&1 | tee "$log"
set -euo pipefail
umask 022

# Verify again inside the target; never trust filenames alone.
cd /input/archives
sha256sum -c <<'CHECKSUMS'
4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c  cryptopp890.zip
adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  libsodium-1.0.22.tar.gz
cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64  libuv-v1.53.0.tar.gz
CHECKSUMS

echo '=== Pinned SDK dependency declarations ==='
cat /input/sdk/cmake/modules/sdklib_libraries.cmake

echo '=== Native Sailfish dependencies ==='
zypper --non-interactive refresh
zypper --non-interactive install --no-recommends \
    cmake openssl-devel libcurl-devel sqlite-devel zlib-devel c-ares-devel \
    'pkgconfig(icu-i18n)' 'pkgconfig(icu-uc)'

# Fail before compiling the external libraries if the native ICU is incomplete.
echo '=== Native ICU preflight ==='
pkg-config --modversion icu-i18n icu-uc
preflight="$(mktemp -d)"
cat > "$preflight/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.20)
project(MegaFishICUPreflight LANGUAGES C CXX)
find_package(ICU REQUIRED COMPONENTS i18n uc data)
add_executable(icu-probe main.cpp)
target_link_libraries(icu-probe PRIVATE ICU::i18n ICU::uc ICU::data)
CMAKE
cat > "$preflight/main.cpp" <<'CPP'
#include <unicode/ucol.h>
#include <unicode/uversion.h>
#include <iostream>
int main() {
    UErrorCode status = U_ZERO_ERROR;
    UCollator* collator = ucol_open("en", &status);
    if (!collator || U_FAILURE(status)) return 1;
    ucol_close(collator);
    std::cout << "Native ICU " << U_ICU_VERSION << ": PASS\n";
    return 0;
}
CPP
cmake -S "$preflight" -B "$preflight/build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$preflight/build" --parallel 2
"$preflight/build/icu-probe"
rpm -qa | sort > /output/native-rpm-inventory.txt
PROVISION

# Refuse to build if Docker cannot detach the only configured network.
# This prevents CMake or an upstream build step from fetching unpinned code.
docker network disconnect bridge "$container"
test "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0
printf '%s\n' '=== Container network detached: offline build ===' | tee -a "$log"

docker exec -i "$container" /bin/bash -s <<'CONTAINER' 2>&1 | tee -a "$log"
set -euo pipefail
umask 022
work=/megafish-sdk-work
mkdir "$work"
prefix="$work/prefix"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/include"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib64/pkgconfig"
export CMAKE_PREFIX_PATH="$prefix"
export CFLAGS='-O2 -fPIC -march=armv8-a'
export CXXFLAGS='-O2 -fPIC -march=armv8-a'

echo '=== Crypto++ 8.9.0 ==='
mkdir "$work/cryptopp"
unzip -q /input/archives/cryptopp890.zip -d "$work/cryptopp"
cd "$work/cryptopp"
if ! make -j4 libcryptopp.a cryptest.exe > /output/cryptopp-build.log 2>&1; then
    tail -n 80 /output/cryptopp-build.log >&2
    exit 1
fi
if ! ./cryptest.exe v > /output/cryptopp-validation.log 2>&1; then
    tail -n 80 /output/cryptopp-validation.log >&2
    exit 1
fi
tail -n 8 /output/cryptopp-validation.log
mkdir -p "$prefix/include/cryptopp"
install -m 644 ./*.h "$prefix/include/cryptopp/"
install -m 644 libcryptopp.a "$prefix/lib/"
ln -s cryptopp "$prefix/include/crypto++"
cat > "$prefix/lib/pkgconfig/libcrypto++.pc" <<PC
prefix=$prefix
libdir=\${prefix}/lib
includedir=\${prefix}/include
Name: Crypto++
Description: Crypto++ native Sailfish build
Version: 8.9.0
Libs: -L\${libdir} -lcryptopp
Libs.private: -pthread
Cflags: -I\${includedir} -I\${includedir}/cryptopp
PC
pkg-config --modversion 'libcrypto++'

echo '=== libsodium 1.0.22 ==='
cd "$work"
tar -xzf /input/archives/libsodium-1.0.22.tar.gz
cd libsodium-1.0.22
if ! ./configure --prefix="$prefix" --libdir="$prefix/lib" \
    --enable-static --disable-shared --with-pic > /output/libsodium-configure.log 2>&1; then
    tail -n 80 /output/libsodium-configure.log >&2
    exit 1
fi
if ! make -j4 > /output/libsodium-build.log 2>&1; then
    tail -n 80 /output/libsodium-build.log >&2
    exit 1
fi
if ! make check > /output/libsodium-validation.log 2>&1; then
    tail -n 80 /output/libsodium-validation.log >&2
    exit 1
fi
tail -n 20 /output/libsodium-validation.log
if ! make install > /output/libsodium-install.log 2>&1; then
    tail -n 80 /output/libsodium-install.log >&2
    exit 1
fi
pkg-config --modversion libsodium

echo '=== libuv 1.53.0 ==='
cd "$work"
tar -xzf /input/archives/libuv-v1.53.0.tar.gz
cmake -S libuv-v1.53.0 -B libuv-build \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$prefix" \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
    -DLIBUV_BUILD_SHARED=ON -DLIBUV_BUILD_TESTS=OFF
if ! cmake --build libuv-build --parallel 4 > /output/libuv-build.log 2>&1; then
    tail -n 80 /output/libuv-build.log >&2
    exit 1
fi
if ! cmake --install libuv-build > /output/libuv-install.log 2>&1; then
    tail -n 80 /output/libuv-install.log >&2
    exit 1
fi

echo '=== Final dependency inventory ==='
for dep in 'libcrypto++' libsodium libuv openssl libcurl sqlite3 zlib libcares icu-i18n icu-uc; do
    printf '%s: ' "$dep"
    pkg-config --modversion "$dep"
done

# Keep upstream checkout read-only and use a fresh build cache.
cp -a /input/sdk "$work/mega-sdk"
cp -a /input/sdk-probe "$work/sdk-probe"
echo '=== Configure minimal SDK (no optional media decoders or CLI) ==='
cmake -S "$work/sdk-probe" -B "$work/mega-build" \
    -DMEGAFISH_SDK_SOURCE="$work/mega-sdk" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
    -DUSE_FREEIMAGE:BOOL=OFF \
    -DUSE_FFMPEG:BOOL=OFF \
    -DUSE_PDFIUM:BOOL=OFF \
    -DUSE_READLINE:BOOL=OFF \
    -DENABLE_MEDIA_FILE_METADATA:BOOL=OFF \
    -DUSE_OPENSSL:BOOL=ON \
    -DFETCHCONTENT_FULLY_DISCONNECTED:BOOL=ON
# Keep the exact CMake configuration for review.
cp "$work/mega-build/CMakeCache.txt" /output/sdk-CMakeCache.txt
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE ENABLE_MEDIA_FILE_METADATA; do
    grep -Fx "$opt:BOOL=OFF" /output/sdk-CMakeCache.txt
done
grep -Fx 'USE_OPENSSL:BOOL=ON' /output/sdk-CMakeCache.txt
cmake --build "$work/mega-build" --target megafish-sdk-probe --parallel 4
binary="$work/mega-build/megafish-sdk-probe"
test -f "$binary"
readelf -h "$binary"
LC_ALL=C readelf -h "$binary" | grep -Eq 'Machine:.*AArch64'
readelf -d "$binary"
export LD_LIBRARY_PATH="$prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
ldd "$binary" | tee /output/runtime-dependencies.txt
if grep -Fq 'not found' /output/runtime-dependencies.txt; then
    echo 'BLOCKED: unresolved runtime dependency' >&2
    exit 1
fi
"$binary"
echo 'SDK COMPILE, LINK AND OFFLINE PROBE: PASS (container only)'
CONTAINER
