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

The GitHub RPM targets Sailfish OS 5.2 on ARM64. A Store build needs its own packaging profile and must pass Jolla’s Harbour RPM validator and manual QA.

| Area | Work for a Store build |
| --- | --- |
| Media | Replace the direct GStreamer worker with supported Qt Multimedia APIs and test video on the Jolla. Check the remaining SDK worker dependencies against the validator. Sailfish Secrets and libcurl are listed. |
| Sharing and PDF | Confirm support with Harbour before relying on `Sharing`, `Sailfish.Share`, the Transfer Engine dependency, or `Sailfish.Office.PDF`. The current allowlists do not list them. A Store build can use its file picker and a system-app hand-off while support is unavailable. |
| Helpers and background work | Install private executables under the app’s share directory and libraries in its permitted library directory. Omit the systemd user timer and secondary desktop entry from the Store package unless Harbour confirms support. Keep foreground sync in the Store build. |
| Submission | Run `sfdk check <rpm>` with the matching ARM64 target. Test a clean install, sign-in with two-factor authentication, transfers, offline access, and foreground sync. Prepare a description, icon, and anonymised screenshots for the listing. |

Keep one codebase and let the package profile select the supported integrations. GitHub and Harpoon can continue offering the full feature set. [Harbour instructions](https://docs.sailfishos.org/Develop/Apps/Harbour/) · [Validator and allowlists](https://github.com/sailfishos/sdk-harbour-rpmvalidator) · [Harbour FAQ](https://harbour.jolla.com/faq)
