# DriveFish for MEGA 0.35.0

Local test candidate for Sailfish OS 5.2.0.15 on the Jolla Phone 2026. This is an upgrade of MegaFish. The launcher shows DriveFish for MEGA and the new cloud-fish icon with a red M badge.

Install over the existing `harbour-megafish` package with `rpm -Uvh`. The upgrade uses the same Sailjail application identity, user configuration, MEGA credential, and offline vault paths. No profile migration is needed for the rebrand.

The Sailfish share menu offers **Upload to DriveFish for MEGA** for accessible files and **Open MEGA link in DriveFish** for supported public links. Browser URL shares, URI lists containing one link, and plain-text links open the link review. The launcher also registers the MEGA scheme and the MEGA web hosts `mega.nz`, `www.mega.nz` and `mega.co.nz`. Sailfish and the originating app decide whether to offer an external handler. The link receiver validates the link before opening the import dialog. File uploads still require a destination and confirmation.

## Mac build

Run `MEGAFISH_ENABLE_FUSE=no bash tools/ci-build.sh --local` from the clean 0.35.0 checkout to use the existing pinned AArch64 Docker image. The verified RPM and checksum are staged in `dist/ci-release`.

## Jolla acceptance checks

1. Close MegaFish and upgrade in place. Open DriveFish for MEGA from the launcher. Check that your saved sign-in resumes and an existing offline file opens.
2. Open a public MEGA file or folder link from another Sailfish app. Check that the app opens the link review. Repeat with a legacy `mega.co.nz` link and with **Share** from Browser. Test once with DriveFish open and once with it closed.
3. From Documents or Gallery, share two permitted files to **Upload to DriveFish for MEGA**. Confirm both appear in the review, pick a test folder, and confirm the upload. Check the files before trying a larger selection.
4. Use **Share** on a DriveFish public link and on a permitted file. Confirm that Sailfish offers its normal share destinations and receives the expected resource.

For device diagnostics, run this from the Mac after the UI checks.

```bash
ssh -tt defaultuser@192.0.2.10 'rpm -q harbour-megafish; devel-su journalctl -b -o cat --no-pager | grep -E "MEGAFISH_(SHARE|LINK)" | tail -n 40' </dev/tty
```

The [feature tracker](MegaFish-feature-tracker.md) records the separate saved sign-in recovery issue and the remaining native checks.
