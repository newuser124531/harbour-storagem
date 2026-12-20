#!/usr/bin/env bash
# Runs inside the pinned ARM64 Sailfish builder after its network is detached.
set -Eeuo pipefail
trap 'printf "SDK build failed at line %s: %s\n" "$LINENO" "$BASH_COMMAND" >&2' ERR
umask 022
export LC_ALL=C
cd /input/archives
sha256sum -c <<'SUMS'
4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c  cryptopp890.zip
adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  libsodium-1.0.22.tar.gz
cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64  libuv-v1.53.0.tar.gz
SUMS
work=/megafish-sdk-work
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
prefix=/megafish-sdk-work/prefix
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
c++ -std=c++17 -O2 -Wall -Wextra -Werror -I"$prefix/include" /input/app/sdk-probe/vault/envelope_test.cpp "$prefix/lib/libsodium.a" -pthread -o "$work/vault-test"
"$work/vault-test"
install -D -m 0644 "$prefix/lib/libsodium.a" /output/vault-crypto/libsodium.a
mkdir -p /output/vault-crypto/include
cp -a "$prefix/include/sodium.h" "$prefix/include/sodium" /output/vault-crypto/include/
cp -a /input/sdk/. "$work/sdk/"
probe=/input/app/sdk-probe/auth-next
trial=/input/app/sdk-probe/disposable-account
flags='-O2 -fPIC -march=armv8-a -fstack-protector-strong -D_FORTIFY_SOURCE=2'
with_fuse=OFF
fuse_args=()
if [ "${MEGAFISH_ENABLE_FUSE:-no}" = yes ]; then
    case "${MEGAFISH_FUSE_API:-auto}" in
        2) fuse_package=fuse ;;
        3) fuse_package=fuse3 ;;
        auto) if pkg-config --exists fuse3; then fuse_package=fuse3; else fuse_package=fuse; fi ;;
        *) echo 'Set MEGAFISH_FUSE_API to auto, 2 or 3.' >&2; exit 2 ;;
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
cmake -S "$probe" -B "$work/build" -DMEGAFISH_SDK_SOURCE="$work/sdk" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DWITH_FUSE="$with_fuse" \
    "${fuse_args[@]}" \
    -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" \
    -DCMAKE_C_FLAGS_RELEASE='-O2 -DNDEBUG' -DCMAKE_CXX_FLAGS_RELEASE='-O2 -DNDEBUG' \
    -DCMAKE_PROJECT_MegaFishAuthQualification_INCLUDE="$trial/target.cmake"
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE USE_LIBUV ENABLE_MEDIA_FILE_METADATA ENABLE_SYNC MEGA_USE_WSUPLOAD; do
    grep -Fx "$opt:BOOL=OFF" "$work/build/CMakeCache.txt"
done
grep -Fx 'ENABLE_CHAT:BOOL=OFF' "$work/build/CMakeCache.txt"
grep -Fx "WITH_FUSE:BOOL=$with_fuse" "$work/build/CMakeCache.txt"
grep -Fx 'USE_OPENSSL:BOOL=ON' "$work/build/CMakeCache.txt"
grep -Fq -- "-idirafter$prefix/include/cryptopp" "$work/build/upstream/CMakeFiles/SDKlib.dir/flags.make"
grep -Fq -- '-fstack-protector-strong' "$work/build/upstream/CMakeFiles/SDKlib.dir/flags.make"
c++ -std=c++17 -O2 -Wall -Wextra -Werror "$trial/trial_test.cpp" -o "$work/trial-test"
"$work/trial-test"
c++ -std=c++17 -O2 -Wall -Wextra -Werror /input/app/sdk-probe/live-next/protocol_test.cpp -o "$work/live-test"
"$work/live-test"
cmake --build "$work/build" --target megafish-auth-qualify megafish-live-worker --parallel 2
for binary in megafish-auth-qualify megafish-live-worker; do
    exe="$work/build/$binary"
    report="/output/$binary-hardening.txt"
    readelf -h -lW -dW "$exe" > "$report"
    grep -Eq 'Machine:.*AArch64' "$report"
    grep -Eq 'Type:.*DYN' "$report"
    grep -Fq GNU_RELRO "$report"
    grep -Eq 'BIND_NOW|FLAGS_1.*NOW' "$report"
    grep -Eq 'GNU_STACK.*RW +0x' "$report"
    ! grep -Eq '\((RPATH|RUNPATH)\)' "$report"
    ldd "$exe" > "/output/$binary-dependencies.txt"
    ! grep -Eq 'not found|/megafish-sdk-work/|/tmp/|/input/' "/output/$binary-dependencies.txt"
    readelf --version-info --wide "$exe" > "/output/$binary-versions.txt"
    awk '/Version needs section/ {needs=1;next} needs && /File: / {for(i=1;i<NF;i++) if($i=="File:") lib=$(i+1)} needs && /Name: / {for(i=1;i<NF;i++) if($i=="Name:") print lib "(" $(i+1) ")(64bit)"}' "/output/$binary-versions.txt" | sort -u > "/output/$binary-caps.txt"
    test -s "/output/$binary-caps.txt"
    while IFS= read -r cap; do rpm -q --whatprovides "$cap" >/dev/null; done < "/output/$binary-caps.txt"
    install -m 0755 "$exe" "/output/$binary"
done
test "$("$work/build/megafish-auth-qualify" --self-test)" = 'MEGAFISH AUTH SELFTEST PASS (synthetic backend only)'
test "$("$work/build/megafish-auth-qualify" --initialise)" = 'MEGAFISH HARDENED INIT PASS'
rc=0
"$work/build/megafish-live-worker" --disposable-gui /tmp </dev/null || rc=$?
test "$rc" = 2
echo 'Native SDK build, hardening and offline tests: PASS.'
