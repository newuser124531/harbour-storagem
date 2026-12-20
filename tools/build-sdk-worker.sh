#!/usr/bin/env bash
# Compile ONLY the new diagnostic worker against the already-built SDK.
# Never install packages, fetch dependencies, or edit the original SDK checkout.
set -euo pipefail
umask 077
source "$(dirname "$0")/common.sh"
require python3
choose_builder
[ "$VERSION" = 0.0.2.1 ] || fail 'Expected 0.0.2.1 source.'
container=megafish-sdk-probe-verified-probe.KX1VS2
old="$ROOT/.sdk-build/verified-probe.KX1VS2"
work=/megafish-sdk-work
sdk="$ROOT/.deps/mega-sdk"
[ "$IMAGE_ID" = sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008 ] || fail 'Unexpected builder image.'
[ "$(docker inspect --type container --format '{{.Image}}' "$container")" = "$IMAGE_ID" ] || fail 'Wrong retained container image.'
[ "$(docker inspect --format '{{.State.Running}}' "$container")" = false ] || fail 'Stop the diagnostic container first.'
[ "$(cat "$old/container-name.txt")" = "$container" ] || fail 'Container evidence mismatch.'
[ "$(cat "$old/builder-image-id.txt")" = "$IMAGE_ID" ] || fail 'Builder evidence mismatch.'
[ "$(shasum -a 256 "$old/megafish-sdk-probe" | awk '{print $1}')" = e99bc4d7371b156d9514b713b34d60f37a97c050af8c68129045f6e44a8aef6a ] || fail 'Original validated probe changed.'
[ "$(git -C "$sdk" rev-parse HEAD)" = 76771e3b2603bbe0d1b61d0e70861e345ae96af5 ] || fail 'SDK checkout changed.'
[ "$(git -C "$sdk" remote get-url origin)" = https://github.com/meganz/sdk.git ] || fail 'Unexpected SDK origin.'
[ "$(git -C "$sdk" rev-parse 'v10.22.0^{commit}')" = "$(git -C "$sdk" rev-parse HEAD)" ] || fail 'SDK tag mismatch.'
[ -z "$(git -C "$sdk" status --porcelain --untracked-files=normal)" ] || fail 'SDK checkout not clean.'
submodules="$(git -C "$sdk" submodule status --recursive)"
if printf '%s\n' "$submodules" | grep -E '^[+U-]' >/dev/null; then fail 'SDK submodule mismatch.'; fi
python3 tools/pin_sdk_worker.py preflight
mkdir -p logs .sdk-build
out="$(mktemp -d "$ROOT/.sdk-build/worker-v0021.XXXXXXXX")"
log="$ROOT/logs/sdk-worker-$(date -u +%Y%m%d-%H%M%S).log"
finish() {
    status=$?
    trap - EXIT
    docker stop -t 2 "$container" >/dev/null 2>&1 || true
    printf '\nRetained container: %s\nLog: %s\nOutput: %s\nExit status: %s\n' "$container" "$log" "$out" "$status"
    exit "$status"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
docker start "$container" >/dev/null
# Ensure the previously provisioned builder remains detached from networking.
if [ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" != 0 ]; then
    [ "$(docker inspect --format '{{range $name, $network := .NetworkSettings.Networks}}{{$name}}{{end}}' "$container")" = bridge ] || fail 'Unexpected container networking.'
    docker network disconnect bridge "$container"
fi
[ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0 ] || fail 'Container networking not detached.'
# Verify historical output and build inputs before touching the retained copy.
docker exec -i "$container" /bin/bash -s <<'CHECK' 2>&1 | tee "$log"
set -euo pipefail
work=/megafish-sdk-work
cd /input/archives
sha256sum -c <<'SUMS'
4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c  cryptopp890.zip
adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  libsodium-1.0.22.tar.gz
cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64  libuv-v1.53.0.tar.gz
SUMS
[ "$(sha256sum "$work/mega-build/megafish-sdk-probe" | awk '{print $1}')" = e99bc4d7371b156d9514b713b34d60f37a97c050af8c68129045f6e44a8aef6a ]
[ -f "$work/prefix/lib/libcryptopp.a" ]
[ -f "$work/prefix/lib/libsodium.a" ]
grep -Fx 'USE_OPENSSL:BOOL=ON' "$work/mega-build/CMakeCache.txt"
grep -Fq -- '-idirafter/megafish-sdk-work/prefix/include/cryptopp' "$work/mega-build/upstream/CMakeFiles/SDKlib.dir/flags.make"
grep -Fq 'target_link_libraries(SDKlib PRIVATE ZLIB::ZLIB)' "$work/sdk-probe/CMakeLists.txt"
# Examine exact API declarations from the pinned on-disk header, not a guessed
# web version. Compilation below type-checks the complete worker against it.
echo '=== Exact SDK public API declarations ==='
for pattern in 'getMiscFlags\(' 'MegaApi\(' 'isLoggedIn\(' 'onRequestFinish\('; do
    grep -nE "$pattern" /input/sdk/include/megaapi.h | head -n 12 || true
done
CHECK
docker cp "$ROOT/sdk-probe/worker.cpp" "$container:$work/sdk-probe/worker.cpp"
docker cp "$ROOT/sdk-probe/worker-target.cmake" "$container:$work/sdk-probe/worker-target.cmake"
worker_sha="$(shasum -a 256 sdk-probe/worker.cpp | awk '{print $1}')"
target_sha="$(shasum -a 256 sdk-probe/worker-target.cmake | awk '{print $1}')"
docker exec -i "$container" /bin/bash -s -- "$worker_sha" "$target_sha" <<'BUILD' 2>&1 | tee -a "$log"
set -euo pipefail
work=/megafish-sdk-work
prefix="$work/prefix"
probe="$work/sdk-probe"
build="$work/mega-build"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib64/pkgconfig"
export CMAKE_PREFIX_PATH="$prefix"
export LC_ALL=C
export CFLAGS='-O2 -fPIC -march=armv8-a'
export CXXFLAGS='-O2 -fPIC -march=armv8-a'
cd "$probe"
printf '%s  worker.cpp\n%s  worker-target.cmake\n' "$1" "$2" | sha256sum -c -
if ! grep -Fxq 'include("${CMAKE_CURRENT_LIST_DIR}/worker-target.cmake")' CMakeLists.txt; then
    printf '\ninclude("${CMAKE_CURRENT_LIST_DIR}/worker-target.cmake")\n' >> CMakeLists.txt
fi
# Reconfigure without clearing any working dependency or compiler caches.
cmake -S "$probe" -B "$build" -DMEGAFISH_SDK_SOURCE="$work/mega-sdk" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
    -DUSE_FREEIMAGE:BOOL=OFF -DUSE_FFMPEG:BOOL=OFF -DUSE_PDFIUM:BOOL=OFF \
    -DUSE_READLINE:BOOL=OFF -DENABLE_MEDIA_FILE_METADATA:BOOL=OFF -DUSE_OPENSSL:BOOL=ON
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE ENABLE_MEDIA_FILE_METADATA; do
    grep -Fx "$opt:BOOL=OFF" "$build/CMakeCache.txt"
done
grep -Fx 'USE_OPENSSL:BOOL=ON' "$build/CMakeCache.txt"
grep -Fq -- "-idirafter$prefix/include/cryptopp" "$build/upstream/CMakeFiles/SDKlib.dir/flags.make"
cmake --build "$build" --target megafish-sdk-worker --parallel 4
binary="$build/megafish-sdk-worker"
readelf -h "$binary" | grep -E 'Class:|Machine:'
readelf -h "$binary" | grep -Eq 'Machine:.*AArch64'
# No private dynamic library path or injected loader environment.
readelf -d "$binary"
if readelf -d "$binary" | grep -E '\((RPATH|RUNPATH)\)' >/dev/null; then
    echo 'BLOCKED: unexpected worker library search path' >&2; exit 1
fi
ldd "$binary" | tee "$work/worker-runtime.txt"
! grep -Fq 'not found' "$work/worker-runtime.txt"
# Preserve the earlier runtime-library footprint. A new dependency is not
# necessarily wrong, but must be reviewed rather than silently packaged.
if grep -Eq '(/megafish-sdk-work/|/tmp/|/input/)' "$work/worker-runtime.txt"; then
    echo 'BLOCKED: non-system dynamic dependency' >&2; exit 1
fi
readelf --version-info --wide "$binary" > "$work/worker-elf-versions.txt"
# Report any new ELF version nodes and verify all worker nodes in the builder.
# The RPM itself will carry generated runtime requirements for device install.
version_caps() {
    readelf --version-info --wide "$1" | awk '
        /Version needs section/ {needs=1; next}
        needs && /File: / {for(i=1;i<NF;i++) if($i=="File:") lib=$(i+1)}
        needs && /Name: / {for(i=1;i<NF;i++) if($i=="Name:") print lib "(" $(i+1) ")(64bit)"}
    ' | sort -u
}
version_caps "$build/megafish-sdk-probe" > "$work/old-version-caps.txt"
version_caps "$binary" > "$work/new-version-caps.txt"
[ -s "$work/new-version-caps.txt" ]
echo '=== Added ELF version nodes (if any) ==='
comm -13 "$work/old-version-caps.txt" "$work/new-version-caps.txt"
while IFS= read -r capability; do
    rpm -q --whatprovides "$capability" >/dev/null || { echo "BLOCKED: $capability" >&2; exit 1; }
done < "$work/new-version-caps.txt"
echo 'Builder ELF version nodes: PASS'
# Offline tests use the exact new artifact; no network command in Docker.
# Minimal Sailfish builders need not ship GNU timeout. Use the available Bash
# process primitives and sleep, retaining TERM/KILL escalation and exit status.
run_bounded() {
    local limit="$1" pid deadline
    shift
    "$@" &
    pid=$!
    deadline=$((SECONDS + limit))
    while kill -0 "$pid" 2>/dev/null; do
        if (( SECONDS >= deadline )); then
            echo 'BLOCKED: offline worker test exceeded deadline' >&2
            kill -TERM "$pid" 2>/dev/null || true
            deadline=$((SECONDS + 2))
            while kill -0 "$pid" 2>/dev/null && (( SECONDS < deadline )); do
                sleep 1
            done
            kill -KILL "$pid" 2>/dev/null || true
            wait "$pid" 2>/dev/null || true
            return 124
        fi
        sleep 1
    done
    wait "$pid"
}
result=$(run_bounded 15 "$binary")
[ "$result" = 'MEGA SDK handle round trip: PASS (offline SDK API only)' ]
printf '%s\n' "$result"
result=$(run_bounded 15 "$binary" --initialise)
[ "$result" = 'MEGAFISH INIT PASS' ]
printf '%s\n' "$result"
sha256sum "$binary" | awk '{print $1}' > "$work/worker-sha256.txt"
echo 'WORKER BUILD AND OFFLINE INITIALISATION: PASS'
BUILD
# Keep the original verified probe and its output directory untouched.
docker cp "$container:$work/mega-build/megafish-sdk-worker" "$out/megafish-sdk-probe"
docker cp "$container:$work/worker-sha256.txt" "$out/worker-sha256.txt"
docker cp "$container:$work/worker-runtime.txt" "$out/runtime-dependencies.txt"
docker cp "$container:$work/worker-elf-versions.txt" "$out/elf-versions.txt"
for file in sdk-zlib-header.diff sdk-probe-zlib.diff native-rpm-inventory.txt; do cp "$old/$file" "$out/$file"; done
printf '%s\n' "$IMAGE_ID" > "$out/builder-image-id.txt"
printf '%s\n' "$container" > "$out/container-name.txt"
python3 tools/pin_sdk_worker.py record "$out"
echo 'Worker artifact pin recorded. Review and stage third_party/sdk-probe-artifact.json before committing.'
