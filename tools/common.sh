#!/usr/bin/env bash
# Shared helpers, compatible with macOS Bash 3.2.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
VERSION="$(cat VERSION)"
fail() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
require() { command -v "$1" >/dev/null 2>&1 || fail "Required command not found: $1"; }
clean_source() {
    git rev-parse --verify HEAD >/dev/null 2>&1 || fail 'Run tools/bootstrap.sh first.'
    [ -z "$(git status --porcelain --untracked-files=normal)" ] || fail 'Source tree is not clean. Inspect git status and commit only reviewed source before building or publishing.'
}
choose_builder() {
    require docker
    IMAGE='ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64:5.2.0.15'
    TARGET='SailfishOS-5.2.0.15-aarch64'
    IMAGE_ID="$(docker image inspect "$IMAGE" --format '{{.Id}}')" || fail "Existing local Docker image not found: $IMAGE"
    [ "$(docker image inspect "$IMAGE_ID" --format '{{.Os}}/{{.Architecture}}')" = linux/arm64 ] || fail 'Expected a Linux ARM64 builder image.'
    printf 'Builder: %s\nImage ID: %s\nTarget: %s\n' "$IMAGE" "$IMAGE_ID" "$TARGET"
}
