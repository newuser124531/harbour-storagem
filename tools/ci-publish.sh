#!/usr/bin/env bash
# Verify local build artefacts before staging or publishing a private release.
set -euo pipefail
source "$(dirname "$0")/common.sh"
[ "$#" -eq 1 ] && [[ "$1" = --draft || "$1" = --publish ]] ||
    fail 'Use --draft to stage or --publish to publish the verified private release.'
mode="$1"
repo=newuser124531/drivefish-for-mega
head="$(git rev-parse HEAD)"
tag="v$VERSION"
directory=dist/ci-release

private_repository() {
    [ "$(gh api "repos/$repo" --jq .private)" = true ] || fail 'Repository is not verified private.'
}

release_info() {
    gh api --paginate "repos/$repo/releases?per_page=100" --jq "
        .[] | select(.tag_name == \"$tag\") |
        {draft, prerelease, assets: [.assets[] | {name, state, digest}]}
    "
}

private_repository
test "$(gh api "repos/$repo/git/ref/heads/main" --jq .object.sha)" = "$head" ||
    fail 'Push the verified build commit to private main first.'
if [ "$mode" = --publish ]; then
    test "$(gh api "repos/$repo/git/ref/tags/$tag" --jq .object.sha)" = "$head" ||
        fail "Push the lightweight tag $tag for the verified build commit first."
fi
verified="$(python3 tools/release_assets.py verify "$directory" "$VERSION" "$head")"
release="$(release_info)"
if [ -z "$release" ]; then
    notes="$(mktemp "dist/drivefish-notes.XXXXXXXX")"
    trap 'rm -f -- "$notes"' EXIT
    git show HEAD:CHANGELOG.md | awk -v heading="## $VERSION" '
        $0 == heading { section = 1; next }
        section && /^## / { section = 0 }
        section
    ' > "$notes"
    test -n "$(tr -d '[:space:]' < "$notes")" || fail "Add changelog notes for $tag."
    private_repository
    gh release create "$tag" --repo "$repo" --target "$head" --draft --prerelease \
        --title "DriveFish for MEGA $VERSION" --notes-file "$notes" "$directory"/*
else
    missing="$(python3 tools/release_assets.py missing "$verified" "$release")"
    if [ -n "$missing" ]; then
        test "$(gh release view "$tag" --repo "$repo" --json isDraft --jq .isDraft)" = true ||
            fail 'Published release assets are incomplete. Review the release on GitHub.'
        uploads=()
        while IFS= read -r filename; do
            uploads+=("$directory/$filename")
        done <<< "$missing"
        private_repository
        gh release upload "$tag" --repo "$repo" "${uploads[@]}"
    fi
fi

release="$(release_info)"
missing="$(python3 tools/release_assets.py missing "$verified" "$release")"
test -z "$missing" || fail 'The release is missing verified assets.'
if [ "$mode" = --publish ]; then
    private_repository
    gh release edit "$tag" --repo "$repo" --verify-tag --draft=false --prerelease=false --latest
    status="$(gh release view "$tag" --repo "$repo" --json isDraft,isPrerelease --jq '.isDraft or .isPrerelease')"
    [ "$status" = false ] || fail 'GitHub did not confirm a regular published release.'
fi
gh release view "$tag" --repo "$repo" --json url,isDraft,isPrerelease,assets \
    --jq '.url,
          (if .isDraft then "Draft" elif .isPrerelease then "Prerelease" else "Published" end),
          (.assets[].name | select(endswith(".aarch64.rpm")))'
