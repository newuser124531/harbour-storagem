#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
require git
require python3
# Refuse a nested Git repository to avoid committing this app to an unrelated project.
if [ ! -e .git ]; then
    if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        fail 'This directory is inside another Git repository. Move it to an independent directory.'
    fi
    git init -b main
fi
if ! git rev-parse --verify HEAD >/dev/null 2>&1; then
    git var GIT_AUTHOR_IDENT >/dev/null || fail 'Configure your Git author identity, then rerun bootstrap.'
    # Explicit source paths only: never git add everything on first import.
    git add .gitignore VERSION LICENSE README.md CHANGELOG.md SECURITY.md THIRD_PARTY_NOTICES.md harbour-megafish.desktop drivefish-for-mega.pro src qml icons rpm tools tests docs sdk-probe third_party
    git diff --cached --check
    git commit -m "MegaFish ${VERSION}: native diagnostic foundation"
fi
clean_source
bash tools/test.sh
printf '\nLocal repository ready. No remote repository or release has been created.\n'
