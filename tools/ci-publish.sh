#!/usr/bin/env bash
# Verify the build and GitHub assets before staging or publishing a release.
set -euo pipefail
source "$(dirname "$0")/common.sh"
usage='Use --draft, --prerelease, --harbour-prerelease, --harbour-public-prerelease, --publish, --check-public or --publish-public.'
[ "$#" -eq 1 ] || fail "$usage"
mode="$1"
profile=full
case "$mode" in
    --draft|--prerelease|--publish) visibility=true ;;
    --harbour-prerelease) visibility=true; profile=harbour; mode=--prerelease ;;
    --harbour-public-prerelease) visibility=false; profile=harbour; mode=--prerelease ;;
    --check-public|--publish-public) visibility=false ;;
    *) fail "$usage" ;;
esac
repo=newuser124531/harbour-storagem
head="$(git rev-parse HEAD)"
tag="v$VERSION"
directory=dist/ci-release
title="Newuser Storage M $VERSION"
if [ "$profile" = harbour ]; then
    tag="$tag-harbour.1"
    directory=dist/harbour-candidate
    title="$title (Harbour candidate)"
fi

verify_visibility() {
    local actual
    actual="$(gh api "repos/$repo" --jq .private)"
    [ "$actual" = "$visibility" ] && return
    if [ "$visibility" = true ]; then fail 'Repository is not verified private.'; fi
    fail 'Repository is not verified public.'
}

# Keep artefacts from the private beta builds out of the first public release.
check_legacy_releases() {
    local legacy
    legacy="$(gh api --paginate "repos/$repo/releases?per_page=100" --jq '
        .[] | select(.draft == false and (.tag_name | test("^v0[.](38[.][0-9]+|39[.][0-5])$"))) |
        select(any(.assets[]; .name | endswith(".rpm") or endswith("-corresponding-source.tar.gz"))) |
        .tag_name
    ')"
    [ -z "$legacy" ] || fail "Private-build release assets still present:
$legacy"
}

release_info() {
    gh api --paginate "repos/$repo/releases?per_page=100" --jq "
        .[] | select(.tag_name == \"$tag\") |
        {draft, prerelease, assets: [.assets[] | {name, state, digest}]}
    "
}

verify_tag() {
    test "$(gh api "repos/$repo/git/ref/tags/$tag" --jq .object.sha)" = "$head" ||
        fail "Push the lightweight tag $tag for the verified build commit first."
}

if [ "$mode" = --check-public ]; then
    check_legacy_releases
    printf '%s\n' 'No legacy release binaries or corresponding-source archives found.'
    exit 0
fi

verify_visibility
if [ "$visibility" = false ]; then check_legacy_releases; fi
test "$(gh api "repos/$repo/git/ref/heads/main" --jq .object.sha)" = "$head" ||
    fail 'Push the verified build commit to main first.'
if [ "$mode" != --draft ]; then verify_tag; fi
verified="$(python3 tools/release_assets.py verify "$directory" "$VERSION" "$head" "$profile")"
assets=("$directory"/*)
if [ "$profile" = harbour ]; then
    report=dist/harbour-validation.txt
    verified="$(python3 tools/release_assets.py harbour-report "$verified" "$report" \
        "$directory/build-info.json" third_party/harbour-validator.lock)"
    assets+=("$report")
fi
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
    if [ "$profile" = harbour ]; then
        cat >> "$notes" <<'NOTES'

This Harbour candidate includes the validator report, the ARM64 RPM, and the corresponding source.

- Media plays using Qt Multimedia. The in-app photo editor can save an edit as a MEGA version or a copy.
- PDFs open in the in-app reader. Profile cleanup uses the Storage M passcode.

Jolla device testing and Store QA are pending.
NOTES
    fi
    verify_visibility
    gh release create "$tag" --repo "$repo" --target "$head" --draft --prerelease \
        --title "$title" --notes-file "$notes" "${assets[@]}"
else
    if [ "$mode" = --prerelease ]; then
        test "$(gh release view "$tag" --repo "$repo" --json isDraft,isPrerelease --jq '.isDraft or .isPrerelease')" = true ||
            fail 'This tag already has a regular release.'
    fi
    missing="$(python3 tools/release_assets.py missing "$verified" "$release")"
    if [ -n "$missing" ]; then
        test "$(gh release view "$tag" --repo "$repo" --json isDraft --jq .isDraft)" = true ||
            fail 'Published release assets are incomplete. Review the release on GitHub.'
        uploads=()
        while IFS= read -r filename; do
            if [ "$profile" = harbour ] && [ "$filename" = harbour-validation.txt ]; then
                uploads+=("$report")
            else
                uploads+=("$directory/$filename")
            fi
        done <<< "$missing"
        verify_visibility
        gh release upload "$tag" --repo "$repo" "${uploads[@]}"
    fi
fi

for attempt in 1 2 3 4 5 6; do
    release="$(release_info)"
    [ -z "$release" ] || break
    [ "$attempt" = 6 ] || sleep 2
done
test -n "$release" || fail 'GitHub has not confirmed the draft yet. Rerun the publish command.'
missing="$(python3 tools/release_assets.py missing "$verified" "$release")"
test -z "$missing" || fail 'The release is missing verified assets.'
if [ "$mode" = --prerelease ]; then
    verify_visibility
    verify_tag
    if [ "$(gh release view "$tag" --repo "$repo" --json isDraft --jq .isDraft)" = true ]; then
        gh release edit "$tag" --repo "$repo" --verify-tag --draft=false --prerelease=true --latest=false
    fi
    test "$(gh release view "$tag" --repo "$repo" --json isDraft,isPrerelease --jq '(.isDraft == false and .isPrerelease == true)')" = true ||
        fail 'GitHub did not confirm a published prerelease.'
elif [ "$mode" != --draft ]; then
    verify_visibility
    verify_tag
    if [ "$mode" = --publish-public ]; then check_legacy_releases; fi
    status="$(gh release view "$tag" --repo "$repo" --json isDraft,isPrerelease --jq '.isDraft or .isPrerelease')"
    if [ "$status" = true ]; then
        gh release edit "$tag" --repo "$repo" --verify-tag --draft=false --prerelease=false --latest
    fi
    status="$(gh release view "$tag" --repo "$repo" --json isDraft,isPrerelease --jq '.isDraft or .isPrerelease')"
    [ "$status" = false ] || fail 'GitHub did not confirm a regular published release.'
fi
gh release view "$tag" --repo "$repo" --json url,isDraft,isPrerelease,assets \
    --jq '.url,
          (if .isDraft then "Draft" elif .isPrerelease then "Prerelease" else "Published" end),
          (.assets[].name | select(endswith(".aarch64.rpm")))'
