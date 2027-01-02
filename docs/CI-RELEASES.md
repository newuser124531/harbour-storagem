# Building and publishing a release

Build on the Mac using the pinned ARM64 image. The manually dispatched GitHub Actions workflow can also produce the same set of release artefacts. [Build guide](BUILDING.md) · [Native Sailfish RPM workflow](../.github/workflows/native-rpm.yml)

## Private testing

1. Update the changelog and feature tracker for the version. Check the newest stable MEGA SDK release and review any update against the pinned build. If it changes, refresh the matching copyright and licence, review compatibility, and rerun the native checks. Keep the seven staged release files with the checkout that built them. [SDK releases](https://github.com/meganz/sdk/releases)
2. Push the built commit to private `main`. For a published release, push the lightweight `v<version>` tag at that same commit.
3. Run `bash tools/publish-private.sh --prerelease` from the build checkout. In Harpoon, enable prereleases for this source. Use `--draft` to prepare a release for review or `--publish` to promote a verified prerelease.

The publisher checks private visibility, the source commit, the ARM64 package, and all seven asset digests. It takes release notes from the changelog and verifies the uploaded assets before publishing. If an upload is interrupted, rerun the publisher from the original checkout with the same build files. A conflicting asset stops publication.

If GitHub reports a different asset, locate the original build or inspect the draft before publishing. Keep the matching corresponding source available alongside every RPM. [Installation with Harpoon](INSTALLATION.md) · [Dependency and licence information](DEPENDENCIES.md)

## Public releases

Preserve the tag on the source commit that built the tested RPM. Keep the RPM, its checksums, the matching corresponding-source archive, and the validation report together. Documentation and screenshots can advance `main` independently of the release tag.

Run `bash tools/ci-publish.sh --check-public` before public distribution. Keep legacy private beta downloads in verified private backups. MEGA confirmed that publishing the corresponding source and RPM requires no app key or separate approval. Keep independent app branding and the SDK notices. [MEGA terms](https://mega.io/terms) · [Third-party notices](../THIRD_PARTY_NOTICES.md)

From a signed-out browser, check that the stable RPM and corresponding source are downloadable. In Harpoon, refresh the stable release and check the installed version under **Settings → About**. Record device results against the exact package. [Release checklist](RELEASE-CHECKLIST.md)

## Jolla Store

Both ARM64 builds target Sailfish OS 5.2. Build the Store candidate with `bash tools/ci-build.sh --local --harbour`. The candidate uses the same Storage M package identity and keeps the core Drive, transfer, and encrypted offline features.

| Area | Store candidate |
| --- | --- |
| Sharing | Retains the Sailfish Share import and launch entries. Sailjail provides sharing through its base profile. Verify files from Gallery and links from Browser with Storage M running and closed, and confirm the runtime package availability with the validator and Jolla. |
| Media and documents | Qt Multimedia uses Sailfish codecs for playback. A Silica editor crops, rotates, and adjusts photos before the usual save-back workflow. A PDF-only MuPDF build renders PDFs privately in-app. Read-only Office previews show formatted content and sheet grids. The full build provides PDF annotations through the installed Documents integration. |
| Background work | Opt-in closed-app folder sync and camera backup use a one-shot Sailfish `timed` event and generated D-Bus activation. The timer uses the shortest configured interval for an unpaused pair. Each activation checks every due pair once, honours Wi-Fi and charging preferences, and yields when Storage M is opened. Silent saved-sign-in access requires an awake, unlocked phone and an available Sailfish Secrets record. |
| Saved sign-in recovery | From Reconnect, choose **Unlock offline storage**, complete Sailfish authentication if prompted, and choose **Sign in with password**. Sign in to the original MEGA account with **Remember sign-in** enabled to reuse the offline key. Destructive profile cleanup retains its existing app-passcode confirmation. |
| Submission | Run `bash tools/check-harbour-rpm.sh` to validate the local ARM64 RPM with Jolla’s validator in the existing builder. The candidate prerelease is tagged `v<version>-harbour.1` and includes the report for that exact RPM. Use `bash tools/ci-publish.sh --harbour-public-prerelease` on a public repository. Complete the Jolla checklist and prepare the description, icon, and anonymised screenshots for Store QA. |

For the 1.0.7 Jolla test, open a remembered account with two folder pairs at the same interval, enable **Sync while closed** in **Automatic sync settings**, and close Storage M. Verify both pairs run when due with the phone awake and unlocked. Repeat with the phone locked and without Wi-Fi when Wi-Fi only is enabled. Open Storage M during a run and verify it takes over cleanly, then turn the switch off and verify the timer stops. Test the preview pulley, saved sign-in recovery on a disposable account with encrypted offline files, and sharing and MEGA link activation from a closed app.

The stable GitHub release and the Harbour submission use the same validated RPM. Keep the matching corresponding source with each distributed build. [Harbour instructions](https://docs.sailfishos.org/Develop/Apps/Harbour/) · [Validator and allowlists](https://github.com/sailfishos/sdk-harbour-rpmvalidator) · [Harbour FAQ](https://harbour.jolla.com/faq)
