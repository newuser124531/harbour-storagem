#!/usr/bin/env bash
set -euo pipefail
[ "$#" -eq 1 ] && [[ "$1" = --draft || "$1" = --prerelease || "$1" = --publish ]] || {
    printf '%s\n' 'Use --draft, --prerelease or --publish for private releases.' >&2
    exit 1
}
exec bash "$(dirname "$0")/ci-publish.sh" "$@"
