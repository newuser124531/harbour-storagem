# Building and publishing a release

Build on the Mac using the pinned ARM64 image. The manually dispatched GitHub Actions workflow can also produce the same set of release artefacts. [Build guide](BUILDING.md) · [Native Sailfish RPM workflow](../.github/workflows/native-rpm.yml)

## Private testing

1. Update the changelog and feature tracker for the version. Check the newest stable MEGA SDK release and review any update against the pinned build. If it changes, refresh the matching copyright and licence, review compatibility, and rerun the native checks. Keep the seven staged release files with the checkout that built them. [SDK releases](https://github.com/meganz/sdk/releases)
2. Push the built commit to private `main`. For a published release, push the lightweight `v<version>` tag at that same commit.
3. Run `bash tools/publish-private.sh --prerelease` from the build checkout. In Harpoon, enable prereleases for this source. Use `--draft` to prepare a release for review or `--publish` to promote a verified prerelease.

The publisher checks private visibility, the source commit, the ARM64 package, and all seven asset digests. It takes release notes from the changelog and verifies the uploaded assets before publishing. If an upload is interrupted, rerun the publisher from the original checkout with the same build files. A conflicting asset stops publication.

If GitHub reports a different asset, locate the original build or inspect the draft before publishing. Keep the matching corresponding source available alongside every RPM. [Installation with Harpoon](INSTALLATION.md) · [Dependency and licence information](DEPENDENCIES.md)

## First public release

1. Keep the tag, RPM, and seven-file release directory from the build that passes the Jolla checklist. Record the results against the installed package and its SHA-256. [Jolla checklist](RELEASE-CHECKLIST.md)
2. MEGA confirmed that publishing the source and RPMs requires no registration, approval, app key, or fee. Verify the independent branding, SDK licence, and service terms. Review historical tags, release assets, and Actions logs for publication. Keep older beta RPMs and their matching source archives in private release backups. [MEGA terms](https://mega.io/terms)
3. Before changing visibility, back up those historical releases privately and verify their RPM and source checksums. Remove their RPMs and corresponding-source archives from the release pages that would become public. Keep each matching archive with its RPM in the backup. Run `bash tools/ci-publish.sh --check-public` while the repository is still private to check the release inventory.
4. Once the repository owner changes visibility, run `bash tools/ci-publish.sh --publish-public` from the exact tested checkout. The command checks public visibility, the legacy asset inventory, the tag, and the staged digests. It can publish a draft or confirm that the matching regular release is already available.
5. From a signed-out browser, check that the RPM, checksums, and corresponding source are downloadable. Refresh the release in Harpoon with repository credentials removed and confirm the installed version in **Settings → About**. Enable private vulnerability reporting for the public repository. [Installation](INSTALLATION.md) · [Security reporting](../SECURITY.md)

## Jolla Store

Both ARM64 builds target Sailfish OS 5.2. Build the Store candidate with `bash tools/ci-build.sh --local --harbour`. The candidate uses the same Storage M package identity and keeps the core Drive, transfer, and encrypted offline features.

| Area | Store candidate |
| --- | --- |
| Sharing | Retains the Sailfish Share import and launch entries. Sailjail provides sharing through its base profile. Verify files from Gallery and links from Browser with Storage M running and closed, and confirm the runtime package availability with the validator and Jolla. |
| Media and documents | Qt Multimedia uses Sailfish codecs for playback. A Silica editor crops, rotates, and adjusts photos before the usual save-back workflow. A PDF-only MuPDF build renders PDFs privately in-app. Read-only Office previews show formatted content and sheet grids. The full build provides PDF annotations through the installed Documents integration. |
| Background work | Folder sync and camera backup are available in the app. The package omits the systemd service and the FUSE mount. Closed-app sync still needs a supported scheduler. Investigate an opt-in `timed` event with Sailfish’s D-Bus activation and confirm it with Jolla before shipping. |
| Profile cleanup | An existing Storage M app passcode verifies cleanup. Saved sign-in and offline storage still use Sailfish Secrets. A dedicated phone security-code prompt requires Jolla to allow the device authenticator calls. |
| Submission | Run `bash tools/check-harbour-rpm.sh` to validate the local ARM64 RPM with Jolla’s validator in the existing builder. The private Store prerelease is tagged `v<version>-harbour.1` and includes the validator report for that exact RPM. Complete the Jolla checklist and prepare the description, icon, and anonymised screenshots for Store QA. |

The full build remains the Harpoon release. Keep the matching corresponding source with either distributed RPM. [Harbour instructions](https://docs.sailfishos.org/Develop/Apps/Harbour/) · [Validator and allowlists](https://github.com/sailfishos/sdk-harbour-rpmvalidator) · [Harbour FAQ](https://harbour.jolla.com/faq)
