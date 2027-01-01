#!/usr/bin/env bash
# Run Jolla's pinned validator in the existing native builder.
set -euo pipefail
source "$(dirname "$0")/common.sh"
require docker
require git
require python3
require shasum

directory=dist/harbour-candidate
head="$(git rev-parse HEAD)"
python3 tools/release_assets.py verify "$directory" "$VERSION" "$head" harbour >/dev/null
rpm="$(python3 -c 'import json, sys; print(json.load(open(sys.argv[1]))["rpm"])' "$directory/build-info.json")"
digest="$(shasum -a 256 "$directory/$rpm" | awk '{print $1}')"
pin="$(cat third_party/harbour-validator.lock)"
[[ "$pin" =~ ^[a-f0-9]{40}$ ]]
image=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008
test "$(docker image inspect --format '{{.Id}} {{.Os}}/{{.Architecture}}' "$image")" = "$image linux/arm64"

work="$(mktemp -d "$ROOT/dist/.harbour-validator.XXXXXXXX")"
container=
cleanup() {
    if [ -n "$container" ]; then docker rm -f "$container" >/dev/null || true; fi
    rm -rf -- "$work"
}
trap cleanup EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
git init -q "$work/validator"
git -C "$work/validator" fetch --quiet --depth 1 https://github.com/sailfishos/sdk-harbour-rpmvalidator.git "$pin"
git -C "$work/validator" checkout --quiet --detach FETCH_HEAD
test "$(git -C "$work/validator" rev-parse HEAD)" = "$pin"
container="$(docker create --rm --pull=never --platform linux/arm64 --network bridge --entrypoint /bin/bash \
    -v "$work/validator:/validator:ro" -v "$ROOT/$directory/$rpm:/candidate/$rpm:ro" \
    "$image" -c 'exec sleep 2147483647')"
docker start "$container" >/dev/null
docker exec "$container" /bin/bash -c '
    set -euo pipefail
    for command in rpm rpm2cpio cpio file objdump readelf; do
        if ! command -v "$command" >/dev/null; then
            zypper --non-interactive refresh
            zypper --non-interactive install --no-recommends rpm cpio file binutils
            break
        fi
    done
'
docker network disconnect bridge "$container"
test "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0

if ! {
    printf 'Validator revision: %s\nRPM SHA-256: %s\n' "$pin" "$digest"
    docker exec -e LC_ALL=C "$container" /bin/bash /validator/rpmvalidation.sh \
        --no-color --config-dir /validator "/candidate/$rpm"
} | tee "$work/report"; then
    cp "$work/report" dist/harbour-validation-attempt.txt
    fail 'Harbour validation failed. The built RPM and validation log are available in dist.'
fi
grep -Fxq "Validation succeeded: /candidate/$rpm" "$work/report"
printf '%s  %s\n' "$digest" "$directory/$rpm" | shasum -a 256 -c -
mv -f "$work/report" dist/harbour-validation.txt
