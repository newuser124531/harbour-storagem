#!/usr/bin/env bash
# Credential-free source applicability check. No changes to the SDK checkout,
# Docker container, installed application or production artifact pin.
set -euo pipefail
umask 077
root="$(cd "$(dirname "$0")/.." && pwd -P)"
sdk="${MEGAFISH_SDK_SOURCE_DIR:-$root/.deps/mega-sdk}"
commit=76771e3b2603bbe0d1b61d0e70861e345ae96af5
patch="$root/third_party/patches/megafish-sdk-v10.22.0-strict-transport.patch"
[ "$(git -C "$sdk" rev-parse HEAD)" = "$commit" ]
[ -z "$(git -C "$sdk" status --porcelain --untracked-files=normal)" ]
[ "$(shasum -a 256 "$sdk/src/posix/net.cpp" | awk '{print $1}')" = 7ceff0576bac2be502466b15c4859cef14a892329edef2bbb32df0f0c8bc2660 ]
[ "$(shasum -a 256 "$sdk/include/megaapi.h" | awk '{print $1}')" = 9d375545abcc49ac93a777636096043316df598df48e2101bea9a5bc7489d0ce ]
git -C "$sdk" apply --check "$patch"
echo 'AUTH FOUNDATION: patch applicability and reviewed source hashes PASS.'
echo 'Not applied to the SDK checkout. No account operation performed.'
if [ "${1:-}" = --local-tests ]; then
    for cmd in c++ pkg-config openssl python3; do command -v "$cmd" >/dev/null || { echo "Optional local test prerequisite missing: $cmd" >&2; exit 2; }; done
    pkg-config --atleast-version=7.85.0 libcurl || { echo 'Optional local tests require libcurl >= 7.85' >&2; exit 2; }
    work="$(mktemp -d "${TMPDIR:-/tmp}/megafish-auth-policy.XXXXXXXX")"
    trap 'rm -rf "$work"' EXIT
    mkdir -p "$work/src/posix"
    cp "$sdk/src/posix/net.cpp" "$work/src/posix/"
    (cd "$work" && git apply "$patch")
    c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only -I"$sdk/include" "$root/sdk-probe/auth-foundation/auth_api_check.cpp"
    python3 "$root/sdk-probe/auth-foundation/test_transport.py" "$work"
fi
