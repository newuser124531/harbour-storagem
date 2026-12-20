#!/usr/bin/env bash
# Development-only: build hardened auth foundation, then qualify it on the Jolla.
# No account credentials, no changes to the released worker or original SDK.
set -euo pipefail
umask 077
source "$(dirname "$0")/common.sh"
require python3
require ssh
choose_builder
[ "$VERSION" = 0.0.2.1 ] || fail 'Expected the installed 0.0.2.1 development baseline.'
container=megafish-sdk-probe-verified-probe.KX1VS2
sdk="$ROOT/.deps/mega-sdk"
patch="$ROOT/third_party/patches/megafish-sdk-v10.22.0-strict-transport.patch"
source_dir="$ROOT/sdk-probe/auth-next"
commit=76771e3b2603bbe0d1b61d0e70861e345ae96af5
baseline="$ROOT/.sdk-build/worker-v0021.O1S8aJqz/megafish-sdk-probe"
baseline_hash=3aabd9db5fa2fe4f9add12562654656c8472d255361f2d432384906407a662ee
[ "$IMAGE_ID" = sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008 ] || fail 'Unexpected builder image.'
[ "$(docker inspect --type container --format '{{.Image}}' "$container")" = "$IMAGE_ID" ] || fail 'Wrong retained container.'
[ "$(docker inspect --format '{{.State.Running}}' "$container")" = false ] || fail 'Existing builder is running; stop it before starting this build.'
[ "$(shasum -a 256 "$baseline" | awk '{print $1}')" = "$baseline_hash" ] || fail 'Working 0.0.2.1 artifact changed.'
[ "$(git -C "$sdk" rev-parse HEAD)" = "$commit" ] || fail 'Wrong SDK checkout.'
[ "$(git -C "$sdk" remote get-url origin)" = https://github.com/meganz/sdk.git ] || fail 'Wrong SDK origin.'
[ "$(git -C "$sdk" rev-parse 'v10.22.0^{commit}')" = "$commit" ] || fail 'Wrong SDK tag.'
[ -z "$(git -C "$sdk" status --porcelain --untracked-files=normal)" ] || fail 'SDK checkout not clean.'
submodules="$(git -C "$sdk" submodule status --recursive)"
if printf '%s\n' "$submodules" | grep -E '^[+U-]' >/dev/null; then fail 'SDK submodule mismatch.'; fi
bash tools/review-auth-foundation.sh
# Fixed source list avoids copying logs, credentials, or accidental build output.
files='CMakeLists.txt session.h mega_backend.h mega_backend.cpp qualify.cpp self_test.h self_test.cpp test_main.cpp'
for file in $files; do [ -f "$source_dir/$file" ] && [ ! -L "$source_dir/$file" ] || fail "Invalid candidate source: $file"; done
patch_sha="$(shasum -a 256 "$patch" | awk '{print $1}')"
# Same reviewed transport source and compiler settings can reuse SDK objects.
# Changes to the candidate worker do not require a full SDK rebuild.
work="/megafish-sdk-work/auth-v003-${patch_sha:0:16}"
mkdir -p "$ROOT/logs" "$ROOT/.sdk-build"
out="$(mktemp -d "$ROOT/.sdk-build/auth-v003.XXXXXXXX")"
log="$ROOT/logs/auth-v003-$(date -u +%Y%m%d-%H%M%S).log"
started=0
finish() {
    status=$?
    trap - EXIT
    if [ "$started" = 1 ]; then docker stop -t 2 "$container" >/dev/null 2>&1 || true; fi
    printf '\nRetained container: %s\nBuild and test log: %s\nOutput: %s\nExit status: %s\n' "$container" "$log" "$out" "$status"
    exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
docker start "$container" >/dev/null
started=1
if [ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" != 0 ]; then
    [ "$(docker inspect --format '{{range $name, $network := .NetworkSettings.Networks}}{{$name}}{{end}}' "$container")" = bridge ] || fail 'Unexpected builder networking.'
    docker network disconnect bridge "$container"
fi
[ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0 ] || fail 'Builder network not detached.'
docker exec "$container" mkdir -p "$work/probe"
# Copy just the changed project files; source hashes checked after transfer.
(cd "$source_dir"; shasum -a 256 $files) > "$out/source-sha256.txt"
for file in $files; do docker cp "$source_dir/$file" "$container:$work/probe/$file"; done
docker cp "$out/source-sha256.txt" "$container:$work/probe/source-sha256.txt"
docker cp "$patch" "$container:$work/strict-transport.patch"
docker exec -i "$container" /bin/bash -s -- "$work" "$patch_sha" "$commit" <<'BUILD' 2>&1 | tee "$log"
set -euo pipefail
umask 077
export LC_ALL=C
export GIT_OPTIONAL_LOCKS=0
work="$1"; patch_sha="$2"; sdk_commit="$3"
prefix=/megafish-sdk-work/prefix
sdk="$work/sdk"; probe="$work/probe"; build="$work/build"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib64/pkgconfig"
export CMAKE_PREFIX_PATH="$prefix"
cd /input/archives
sha256sum -c <<'SUMS'
4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c  cryptopp890.zip
adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  libsodium-1.0.22.tar.gz
cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64  libuv-v1.53.0.tar.gz
SUMS
[ "$(git -c safe.directory=/input/sdk -C /input/sdk rev-parse HEAD)" = "$sdk_commit" ]
[ -z "$(git -c safe.directory=/input/sdk -C /input/sdk status --porcelain --untracked-files=normal)" ]
[ -f "$prefix/lib/libcryptopp.a" ] && [ -f "$prefix/lib/libsodium.a" ]
[ "$(pkg-config --modversion 'libcrypto++')" = 8.9.0 ]
[ "$(pkg-config --modversion libsodium)" = 1.0.22 ]
grep -Fx 'Cflags: -I${includedir} -idirafter${includedir}/cryptopp' "$prefix/lib/pkgconfig/libcrypto++.pc"
cd "$probe"; sha256sum -c source-sha256.txt
printf '%s  %s\n' "$patch_sha" "$work/strict-transport.patch" | sha256sum -c -
# Only prepare a separate SDK source tree. Verify exact reviewed files on the
# first run, and compare all tracked contents to the pinned source on retries.
if [ ! -f "$work/sdk-ready" ]; then
    # Do not reuse a partial copy from a failed preparation step.
    if [ -e "$sdk" ]; then mv "$sdk" "$work/sdk-incomplete.$(date +%s)"; fi
    mkdir "$sdk"
    cp -a /input/sdk/. "$sdk/"
    printf '%s  %s\n' \
        7ceff0576bac2be502466b15c4859cef14a892329edef2bbb32df0f0c8bc2660 "$sdk/src/posix/net.cpp" \
        9d375545abcc49ac93a777636096043316df598df48e2101bea9a5bc7489d0ce "$sdk/include/megaapi.h" | sha256sum -c -
    git -c safe.directory="$sdk" -C "$sdk" apply --check "$work/strict-transport.patch"
    git -c safe.directory="$sdk" -C "$sdk" apply "$work/strict-transport.patch"
    printf '%s\n' "$patch_sha" > "$work/sdk-ready"
fi
[ "$(cat "$work/sdk-ready")" = "$patch_sha" ]
[ "$(git -c safe.directory="$sdk" -C "$sdk" rev-parse HEAD)" = "$sdk_commit" ]
git -c safe.directory="$sdk" -C "$sdk" apply --reverse --check "$work/strict-transport.patch"
# The new helper is untracked by design; no other source modifications allowed.
expected_status=$(printf ' M src/posix/net.cpp\n?? src/posix/megafish_tls_policy.h')
[ "$(git -c safe.directory="$sdk" -C "$sdk" status --porcelain --untracked-files=all)" = "$expected_status" ]
# Verify the exact resulting source, including the unchanged portions of net.cpp.
# git apply --reverse to a scratch copy, never to the build source itself.
scratch="$(mktemp -d "$work/review.XXXXXXXX")"
mkdir -p "$scratch/src/posix"
cp "$sdk/src/posix/net.cpp" "$sdk/src/posix/megafish_tls_policy.h" "$scratch/src/posix/"
(cd "$scratch"; git apply --reverse "$work/strict-transport.patch")
cmp "$scratch/src/posix/net.cpp" /input/sdk/src/posix/net.cpp
[ ! -e "$scratch/src/posix/megafish_tls_policy.h" ]
rm -rf "$scratch"
# Validate the exact target compiler's zlib header precedence before compiling.
printf '#include <zlib.h>\nint main(){return ::crc32(0L, Z_NULL, 0) != 0;}\n' > "$work/zlib-check.cpp"
c++ -std=c++17 $(pkg-config --cflags 'libcrypto++' zlib) "$work/zlib-check.cpp" $(pkg-config --libs zlib) -o "$work/zlib-check"
"$work/zlib-check"
echo '=== Native authentication lifecycle regression ==='
c++ -std=c++17 -O2 -DNDEBUG -Wall -Wextra -Werror "$probe/self_test.cpp" "$probe/test_main.cpp" -o "$work/auth-state-test"
"$work/auth-state-test"
echo '=== Hardened SDK configuration and incremental build ==='
flags='-O2 -fPIC -march=armv8-a -fstack-protector-strong -D_FORTIFY_SOURCE=2'
cmake -S "$probe" -B "$build" -DMEGAFISH_SDK_SOURCE="$sdk" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
    -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags" \
    -DCMAKE_C_FLAGS_RELEASE='-O2 -DNDEBUG' -DCMAKE_CXX_FLAGS_RELEASE='-O2 -DNDEBUG'
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE USE_LIBUV ENABLE_MEDIA_FILE_METADATA ENABLE_SYNC ENABLE_CHAT MEGA_USE_WSUPLOAD; do
    grep -Fx "$opt:BOOL=OFF" "$build/CMakeCache.txt"
done
grep -Fx 'USE_OPENSSL:BOOL=ON' "$build/CMakeCache.txt"
grep -Fq -- "-idirafter$prefix/include/cryptopp" "$build/upstream/CMakeFiles/SDKlib.dir/flags.make"
grep -Fq -- '-fstack-protector-strong' "$build/upstream/CMakeFiles/SDKlib.dir/flags.make"
cmake --build "$build" --target megafish-auth-qualify --parallel 4
binary="$build/megafish-auth-qualify"
echo '=== ELF architecture and hardening ==='
readelf -h -lW -dW "$binary" > "$work/elf-hardening.txt"
cat "$work/elf-hardening.txt"
grep -Eq 'Machine:.*AArch64' "$work/elf-hardening.txt"
grep -Eq 'Type:.*DYN' "$work/elf-hardening.txt"
grep -Fq GNU_RELRO "$work/elf-hardening.txt"
grep -Eq 'BIND_NOW|FLAGS_1.*NOW' "$work/elf-hardening.txt"
grep -Eq 'GNU_STACK.*RW +0x' "$work/elf-hardening.txt"
! grep -Eq '\((RPATH|RUNPATH)\)' "$work/elf-hardening.txt"
ldd "$binary" | tee "$work/runtime-dependencies.txt"
! grep -Eq 'not found|/megafish-sdk-work/|/tmp/|/input/' "$work/runtime-dependencies.txt"
readelf --version-info --wide "$binary" > "$work/elf-versions.txt"
awk '/Version needs section/ {needs=1; next} needs && /File: / {for(i=1;i<NF;i++) if($i=="File:") lib=$(i+1)} needs && /Name: / {for(i=1;i<NF;i++) if($i=="Name:") print lib "(" $(i+1) ")(64bit)"}' "$work/elf-versions.txt" | sort -u > "$work/version-caps.txt"
[ -s "$work/version-caps.txt" ]
while IFS= read -r cap; do rpm -q --whatprovides "$cap" >/dev/null || { printf 'Missing builder ABI: %s\n' "$cap"; exit 1; }; done < "$work/version-caps.txt"
# The worker uses an internal hard process deadline; no GNU timeout dependency.
[ "$("$binary" --self-test)" = 'MEGAFISH AUTH SELFTEST PASS (synthetic backend only)' ]
echo 'MEGAFISH AUTH SELFTEST PASS (synthetic backend only)'
[ "$("$binary" --initialise)" = 'MEGAFISH HARDENED INIT PASS' ]
echo 'MEGAFISH HARDENED INIT PASS'
if "$binary" --login; then echo 'BLOCKED: unexpected credential entry point'; exit 1; fi
sha256sum "$binary" | awk '{print $1}' > "$work/worker-sha256.txt"
echo 'HARDENED WORKER BUILD: PASS (container, no accounts)'
BUILD
for file in elf-hardening.txt runtime-dependencies.txt elf-versions.txt version-caps.txt worker-sha256.txt; do docker cp "$container:$work/$file" "$out/$file"; done
docker cp "$container:$work/build/megafish-auth-qualify" "$out/megafish-auth-qualify"
sha="$(cat "$out/worker-sha256.txt")"
[ "$(shasum -a 256 "$out/megafish-auth-qualify" | awk '{print $1}')" = "$sha" ] || fail 'Worker transfer integrity failure.'
printf '%s\n' "$commit" > "$out/sdk-commit.txt"
printf '%s\n' "$patch_sha" > "$out/transport-patch-sha256.txt"
printf '%s\n' "$IMAGE_ID" > "$out/builder-image-id.txt"
docker stop -t 2 "$container" >/dev/null
started=0
# Do not reuse a writable device file; stream the hash-pinned binary into a
# fresh owner-only directory. Use normal SSH host authentication. No root, RPM,
# account access, or permanent installation. This is not a Sailjail test.
if [ "${1:-}" = --build-only ]; then
    echo 'Device execution skipped at user request.' | tee -a "$log"
    exit 0
fi
remote=$(cat <<'REMOTE'
set -eu
umask 077
[ "$(id -u)" != 0 ]
[ "$(uname -m)" = aarch64 ]
tmp=$(mktemp -d /tmp/megafish-auth-XXXXXXXX)
trap "rm -rf -- \"$tmp\"" EXIT
bin="$tmp/qualify"
cat > "$bin"
printf "%s  %s\n" "$1" "$bin" | sha256sum -c -
chmod 700 "$bin"
echo "=== Device hardened worker test (normal SSH user, not Sailjail) ==="
env -i PATH=/usr/bin:/bin "$bin" --self-test
env -i PATH=/usr/bin:/bin "$bin" --initialise
env -i PATH=/usr/bin:/bin "$bin" --public-request
echo "DEVICE QUALIFICATION: PASS (public SDK request only)"
REMOTE
)
# The fixed remote script contains no single quotes; hash is a hex string.
case "$remote" in *\'*) fail 'Unexpected remote shell quoting';; esac
ssh -T -o ConnectTimeout=10 "${MEGAFISH_DEVICE_SSH:?Set MEGAFISH_DEVICE_SSH to defaultuser@phone-host}" "bash -c '$remote' bash $sha" < "$out/megafish-auth-qualify" 2>&1 | tee -a "$log"
echo 'Combined development build and device qualification completed. No account entry enabled.' | tee -a "$log"
