#!/usr/bin/env bash
# Check the pinned SDK and the transport patch without changing the source checkout.
set -euo pipefail
umask 077
root="$(cd "$(dirname "$0")/.." && pwd -P)"
sdk="${DRIVEFISH_SDK_SOURCE_DIR:-$root/.deps/mega-sdk}"
source "$root/third_party/mega-sdk.lock"
patch="$root/third_party/patches/mega-sdk-strict-transport.patch"
[ "$(git -C "$sdk" rev-parse HEAD)" = "$MEGA_SDK_COMMIT" ]
[ -z "$(git -C "$sdk" status --porcelain --untracked-files=normal)" ]
[ "$(shasum -a 256 "$sdk/src/posix/net.cpp" | awk '{print $1}')" = "$MEGA_SDK_NET_SHA256" ]
[ "$(shasum -a 256 "$sdk/include/megaapi.h" | awk '{print $1}')" = "$MEGA_SDK_API_SHA256" ]
git -C "$sdk" apply --check "$patch"
echo 'AUTH FOUNDATION: patch applicability and reviewed source hashes PASS.'
echo 'Not applied to the SDK checkout. No account operation performed.'
if [ "${1:-}" = --local-tests ]; then
    for cmd in c++ pkg-config openssl python3; do command -v "$cmd" >/dev/null || { echo "Optional local test prerequisite missing: $cmd" >&2; exit 2; }; done
    pkg-config --atleast-version=7.85.0 libcurl || { echo 'Optional local tests require libcurl >= 7.85' >&2; exit 2; }
    work="$(mktemp -d "${TMPDIR:-/tmp}/drivefish-auth-policy.XXXXXXXX")"
    trap 'rm -rf "$work"' EXIT
    mkdir -p "$work/src/posix"
    cp "$sdk/src/posix/net.cpp" "$work/src/posix/"
    (cd "$work" && git apply "$patch")
    c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only -I"$sdk/include" "$root/sdk/auth-foundation/auth_api_check.cpp"
    python3 "$root/sdk/auth-foundation/test_transport.py" "$work"
fi
