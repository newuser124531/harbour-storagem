# Installation and updates

DriveFish targets Sailfish OS 5.2 on ARM64, initially the Jolla Phone (2026). [Release checklist](RELEASE-CHECKLIST.md)

For manual installation, download the `harbour-drivefish-for-mega-…aarch64.rpm` and its SHA-256 file. Verify the checksum before installing. Close DriveFish, then run `devel-su rpm -Uvh <path-to-rpm>` on a phone with Developer Mode. [GitHub Releases](https://github.com/newuser124531/drivefish-for-mega/releases)

On first launch, sign in to MEGA. You can set up offline folders and sync rules from **Offline**. Install upgrades over the existing package to keep saved sign-ins, offline files and settings.

DriveFish registers as a handler for MEGA links. The native Sailfish share sheet offers **Open MEGA link in DriveFish for MEGA** and **Upload to DriveFish for MEGA** for supported shares. Review shared files and choose a destination before uploading.

## Harpoon

Add the DriveFish repository as a release source. To access private releases, add a fine-grained GitHub token under **Settings → Access tokens**. Give the token **Contents → Read-only** permission for this repository. Refresh the app entry to find a published update. [DriveFish repository](https://github.com/newuser124531/drivefish-for-mega) · [Harpoon documentation](https://github.com/JuhaniLehtimaeki/Harpoon)

## Report a problem

If DriveFish fails to start, close and reopen it from the launcher. If it still fails, reinstall the current RPM over the existing installation.

Open **Settings → About → Copy diagnostic report**. If saved sign-in is blocked, pull down **Settings** from the sign-in screen to reach About. Copy the report immediately after the failure and before restarting. Share the build version and the shortest steps that reproduce the issue. [Reporting guidance](../SECURITY.md)
