#!/usr/bin/env bash
# Runs inside the pinned ARM64 Sailfish builder after its network is detached.
set -Eeuo pipefail
trap 'printf "SDK build failed at line %s: %s\n" "$LINENO" "$BASH_COMMAND" >&2' ERR
umask 022
export LC_ALL=C
cd /input/archives
awk 'NF && $1 !~ /^#/ {print $2 "  " $1}' /input/app/third_party/sdk-archives.lock | sha256sum -c -
work=/drivefish-sdk-work
prefix="$work/prefix"
mkdir -p "$prefix/lib/pkgconfig" "$prefix/include/cryptopp" "$work/cryptopp" "$work/sdk"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib64/pkgconfig"
export CMAKE_PREFIX_PATH="$prefix"
export CFLAGS='-O2 -fPIC -march=armv8-a -fstack-protector-strong -D_FORTIFY_SOURCE=2'
export CXXFLAGS="$CFLAGS"
unzip -q /input/archives/cryptopp890.zip -d "$work/cryptopp"
cd "$work/cryptopp"
make -j2 libcryptopp.a cryptest.exe
./cryptest.exe v
install -m 644 ./*.h "$prefix/include/cryptopp/"
install -m 644 libcryptopp.a "$prefix/lib/"
ln -s cryptopp "$prefix/include/crypto++"
cat > "$prefix/lib/pkgconfig/libcrypto++.pc" <<'PC'
prefix=/drivefish-sdk-work/prefix
libdir=${prefix}/lib
includedir=${prefix}/include
Name: Crypto++
Description: Crypto++ native Sailfish build
Version: 8.9.0
Libs: -L${libdir} -lcryptopp
Libs.private: -pthread
Cflags: -I${includedir} -idirafter${includedir}/cryptopp
PC
cd "$work"
tar -xzf /input/archives/libsodium-1.0.22.tar.gz
cd libsodium-1.0.22
./configure --prefix="$prefix" --libdir="$prefix/lib" --enable-static --disable-shared --with-pic
make -j2
make check
make install
test "$(pkg-config --modversion 'libcrypto++')" = 8.9.0
test "$(pkg-config --modversion libsodium)" = 1.0.22
c++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$prefix/include" /input/app/sdk/vault/envelope_test.cpp "$prefix/lib/libsodium.a" -pthread -o "$work/vault-test"
"$work/vault-test"
install -D -m 0644 "$prefix/lib/libsodium.a" /output/vault-crypto/libsodium.a
mkdir -p /output/vault-crypto/include
cp -a "$prefix/include/sodium.h" "$prefix/include/sodium" /output/vault-crypto/include/
cp -a /input/sdk/. "$work/sdk/"
source_dir=/input/app/sdk
with_fuse=OFF
fuse_args=()
icu_args=()
profile="${STORAGEM_PROFILE:-full}"
if [ "$profile" = harbour ]; then
    cd /input/archives
    awk 'NF && $1 !~ /^#/ {print $2 "  " $1}' /input/app/third_party/harbour-archives.lock | sha256sum -c -
    mkdir "$work/icu"
    tar -xzf /input/archives/icu4c-79.1-sources.tgz -C "$work/icu" --strip-components=1
    cd "$work/icu/source"
    ./configure --prefix="$prefix" --libdir="$prefix/lib" --enable-static --disable-shared \
        --with-data-packaging=static --disable-tests --disable-samples
    make -j2
    make install
    icu_args+=("-DICU_ROOT=$prefix")
    for component in I18N UC DATA; do
        library="$prefix/lib/libicu${component,,}.a"
        test -f "$library"
        icu_args+=("-DICU_${component}_LIBRARY_RELEASE=$library")
    done
fi
if [ "${DRIVEFISH_ENABLE_FUSE:-no}" = yes ]; then
    case "${DRIVEFISH_FUSE_API:-auto}" in
        2) fuse_package=fuse ;;
        3) fuse_package=fuse3 ;;
        auto) if pkg-config --exists fuse3; then fuse_package=fuse3; else fuse_package=fuse; fi ;;
        *) echo 'Set DRIVEFISH_FUSE_API to auto, 2 or 3.' >&2; exit 2 ;;
    esac
    pkg-config --exists "$fuse_package"
    fuse_include="$(pkg-config --variable=includedir "$fuse_package")"
    if [ ! -f "$fuse_include/fuse_common.h" ]; then fuse_include="$fuse_include/$fuse_package"; fi
    fuse_library="$(pkg-config --variable=libdir "$fuse_package")/lib$fuse_package.so"
    if [ ! -f "$fuse_include/fuse_common.h" ] || [ ! -f "$fuse_library" ]; then
        echo "Missing headers or shared library for $fuse_package." >&2
        exit 1
    fi
    fuse_args+=("-DFUSE_INCLUDE_DIR=$fuse_include" "-DFUSE_LIBRARY=$fuse_library")
    with_fuse=ON
fi
printf 'MEGA SDK FUSE backend: %s\n' "$with_fuse"
cmake -S "$source_dir" -B "$work/build" -DDRIVEFISH_SDK_SOURCE="$work/sdk" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DWITH_FUSE="$with_fuse" \
    "${fuse_args[@]}" \
    "${icu_args[@]}" \
    -DCMAKE_C_FLAGS="$CFLAGS" -DCMAKE_CXX_FLAGS="$CXXFLAGS" \
    -DCMAKE_C_FLAGS_RELEASE='-O2 -DNDEBUG' -DCMAKE_CXX_FLAGS_RELEASE='-O2 -DNDEBUG'
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE USE_LIBUV ENABLE_MEDIA_FILE_METADATA ENABLE_SYNC MEGA_USE_WSUPLOAD; do
    grep -Fx "$opt:BOOL=OFF" "$work/build/CMakeCache.txt"
done
grep -Fx 'ENABLE_CHAT:BOOL=OFF' "$work/build/CMakeCache.txt"
grep -Fx "WITH_FUSE:BOOL=$with_fuse" "$work/build/CMakeCache.txt"
grep -Fx 'USE_OPENSSL:BOOL=ON' "$work/build/CMakeCache.txt"
grep -Fq -- "-idirafter$prefix/include/cryptopp" "$work/build/upstream/CMakeFiles/SDKlib.dir/flags.make"
grep -Fq -- '-fstack-protector-strong' "$work/build/upstream/CMakeFiles/SDKlib.dir/flags.make"
c++ -std=c++17 -O2 -Wall -Wextra -Werror /input/app/sdk/worker/protocol_test.cpp -o "$work/live-test"
"$work/live-test"
cmake --build "$work/build" --target drivefish-sdk-check drivefish-live-worker --parallel 2
for binary in drivefish-sdk-check drivefish-live-worker; do
    exe="$work/build/$binary"
    report="/output/$binary-hardening.txt"
    readelf -h -lW -dW "$exe" > "$report"
    grep -Eq 'Machine:.*AArch64' "$report"
    grep -Eq 'Type:.*DYN' "$report"
    grep -Fq GNU_RELRO "$report"
    grep -Eq 'BIND_NOW|FLAGS_1.*NOW' "$report"
    grep -Eq 'GNU_STACK.*RW +0x' "$report"
    ! grep -Eq '\((RPATH|RUNPATH)\)' "$report"
    if [ "$profile" = harbour ] && grep -Eq 'NEEDED.*\[lib(icu|cares)' "$report"; then
        echo 'Harbour worker has an unapproved direct ICU or c-ares dependency.' >&2
        exit 1
    fi
    ldd "$exe" > "/output/$binary-dependencies.txt"
    ! grep -Eq 'not found|/drivefish-sdk-work/|/tmp/|/input/' "/output/$binary-dependencies.txt"
    readelf --version-info --wide "$exe" > "/output/$binary-versions.txt"
    awk '/Version needs section/ {needs=1;next} needs && /File: / {for(i=1;i<NF;i++) if($i=="File:") lib=$(i+1)} needs && /Name: / {for(i=1;i<NF;i++) if($i=="Name:") print lib "(" $(i+1) ")(64bit)"}' "/output/$binary-versions.txt" | sort -u > "/output/$binary-caps.txt"
    test -s "/output/$binary-caps.txt"
    while IFS= read -r cap; do rpm -q --whatprovides "$cap" >/dev/null; done < "/output/$binary-caps.txt"
done
install -m 0755 "$work/build/drivefish-live-worker" /output/drivefish-live-worker
test "$("$work/build/drivefish-sdk-check")" = 'DRIVEFISH HARDENED INIT PASS'
rc=0
"$work/build/drivefish-live-worker" --session /tmp </dev/null || rc=$?
test "$rc" = 2
echo 'Native SDK build, hardening and offline tests: PASS.'
