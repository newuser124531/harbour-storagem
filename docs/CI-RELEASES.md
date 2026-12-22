# Building and publishing a release

Build on the Mac using the pinned ARM64 image. The manually dispatched GitHub Actions workflow can also produce the same set of release artefacts. [Build guide](BUILDING.md) · [Native Sailfish RPM workflow](../.github/workflows/native-rpm.yml)

## Private testing

1. Update the changelog and feature tracker for the version. Keep the seven staged release files with the checkout that built them.
2. Push the built commit to private `main`. For a published release, push the lightweight `v<version>` tag at that same commit.
3. From the build checkout, run `bash tools/ci-publish.sh --draft` to stage for review or `bash tools/ci-publish.sh --publish` to publish a regular release for Harpoon.

The publisher checks the build’s version, commit, ARM64 target and file digests. It takes release notes from the changelog and verifies each GitHub asset before promoting the draft to a regular release. If an upload is interrupted, rerun the publisher from the original checkout to upload missing assets. A conflicting asset stops publication.

If GitHub reports a different asset, locate the original build or inspect the draft before publishing. Keep the matching corresponding source available alongside every RPM. [Installation with Harpoon](INSTALLATION.md) · [Dependency and licence information](DEPENDENCIES.md)

## First public release

1. Keep the tag, RPM and seven-file release directory from the build that passes the Jolla checklist. Record the results against the installed package and its SHA-256. [Jolla checklist](RELEASE-CHECKLIST.md)
2. Record MEGA’s response on releasing the app. Review historical tags, release assets and any Actions logs for publication. Keep the older RPMs and their corresponding-source archives in the private release backups. Those builds include the earlier RAW decoder and some also bundle HEVC libraries.
3. Before changing visibility, back up those historical releases privately and verify their RPM and source checksums. Remove their RPMs and corresponding-source archives from the release pages that would become public. Keep each matching archive with its RPM in the backup. Run `bash tools/ci-publish.sh --check-public` while the repository is still private to check the release inventory.
4. Once the repository owner changes visibility, run `bash tools/ci-publish.sh --publish-public` from the exact tested checkout. The command checks public visibility, the legacy asset inventory, the tag and the staged digests. It can publish a draft or confirm that the matching regular release is already available.
5. From a signed-out browser, check that the RPM, checksums and corresponding source are downloadable. Refresh the release in Harpoon with repository credentials removed and confirm the installed version in **Settings → About**. Enable private vulnerability reporting for the public repository. [Installation](INSTALLATION.md) · [Security reporting](../SECURITY.md)
