#!/usr/bin/env bash
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
printf 'Target toolchain inventory\n'
for cmd in cmake c++ pkg-config readelf; do
    if command -v "$cmd" >/dev/null 2>&1; then
        printf '\n%s\n' "$cmd"
        "$cmd" --version | sed -n '1,2p'
    else printf 'MISSING: %s\n' "$cmd"; fi
done
for dep in openssl libcurl sqlite3 libsodium libcrypto libuv zlib libcares libcryptopp cryptopp; do
    if command -v pkg-config >/dev/null && pkg-config --exists "$dep"; then
        printf '%s: %s\n' "$dep" "$(pkg-config --modversion "$dep")"
    else printf '%s: not exposed by target pkg-config\n' "$dep"; fi
done
command -v cmake >/dev/null || { echo 'BLOCKED: target CMake missing'; exit 2; }
command -v c++ >/dev/null || { echo 'BLOCKED: target C++ compiler missing'; exit 2; }
command -v readelf >/dev/null || { echo 'BLOCKED: target readelf missing'; exit 2; }
[ -f .deps/mega-sdk/CMakeLists.txt ] || { echo 'BLOCKED: pinned SDK checkout not visible in target'; exit 2; }
printf '\nCompiler target: '
c++ -dumpmachine
mkdir -p .sdk-build
# A unique build directory avoids reusing a previous target or CMake cache.
build="$(mktemp -d "$root/.sdk-build/probe.XXXXXXXX")"
cmake -S "$root/sdk-probe" -B "$build" -DMEGAFISH_SDK_SOURCE="$root/.deps/mega-sdk" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --target megafish-sdk-probe --parallel 2
binary="$build/megafish-sdk-probe"
[ -f "$binary" ] || { echo 'BLOCKED: no linked probe executable'; exit 2; }
readelf -h "$binary"
LC_ALL=C readelf -h "$binary" | grep -Eq 'Machine:.*AArch64' || { echo 'BLOCKED: probe is not AArch64'; exit 2; }
readelf -d "$binary"
printf '\nCOMPILE/LINK: PASS (AArch64 ELF). Runtime is not established.\nExecutable: %s\n' "$binary"
