#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
require git
require python3
clean_source
choose_builder
source third_party/mega-sdk.lock
mkdir -p .deps logs
sdk="$ROOT/.deps/mega-sdk"
# Only clone the pinned release from the official upstream. No prebuilt libraries.
if [ ! -e "$sdk" ]; then
    git clone --depth 1 --branch "$MEGA_SDK_TAG" "$MEGA_SDK_URL" "$sdk"
fi
[ -d "$sdk/.git" ] || fail 'Unexpected existing SDK checkout.'
[ "$(git -C "$sdk" remote get-url origin)" = "$MEGA_SDK_URL" ] || fail 'SDK origin mismatch.'
commit="$(git -C "$sdk" rev-parse HEAD)"
[ "$commit" = "$MEGA_SDK_COMMIT" ] || fail "SDK commit does not match the full release pin: $commit"
[ "$(git -C "$sdk" rev-parse "$MEGA_SDK_TAG^{commit}")" = "$commit" ] || fail 'SDK tag does not match HEAD.'
[ -z "$(git -C "$sdk" status --porcelain --untracked-files=normal)" ] || fail 'SDK source is dirty; use a reviewed clean checkout.'
# If upstream declares submodules, use only commits recorded by the pinned tree.
git -C "$sdk" submodule update --init --recursive
printf '%s\n' "$commit" > .deps/mega-sdk-commit.txt
stamp="$(date -u +%Y%m%d-%H%M%S)"
log="logs/sdk-probe-${VERSION}-${stamp}.log"
printf 'SDK %s, commit %s\nBuilder image ID: %s\n' "$MEGA_SDK_TAG" "$commit" "$IMAGE_ID" | tee "$log"
# Mount only the pinned SDK and probe sources, not the Git repository or host home.
# The SDK checkout stays read-only. Build outputs remain in an ignored directory.
mkdir -p .sdk-build
# Install nothing automatically here: report the exact missing target tools/deps.
docker run --rm --platform linux/arm64 --entrypoint /bin/bash \
    -v "$sdk:/source/.deps/mega-sdk:ro" \
    -v "$ROOT/sdk-probe:/source/sdk-probe:ro" \
    -v "$ROOT/tools/sdk-target-probe.sh:/source/tools/sdk-target-probe.sh:ro" \
    -v "$ROOT/.sdk-build:/source/.sdk-build" \
    "$IMAGE_ID" /source/tools/sdk-target-probe.sh 2>&1 | tee -a "$log"
printf '\nSDK compile/link probe completed. Device execution and authentication remain unverified.\nLog: %s\n' "$log"
