# Installation and updates

DriveFish targets Sailfish OS 5.2 on ARM64, initially the Jolla Phone (2026). See the [release checklist](RELEASE-CHECKLIST.md) for validation status.

Download the `harbour-drivefish-for-mega-…aarch64.rpm` and its SHA-256 file from [DriveFish releases](https://github.com/newuser124531/drivefish-for-mega/releases). Verify the checksum before installing. On a phone with Developer Mode, use `devel-su rpm -Uvh <path-to-rpm>` after closing the app.

On first launch, sign in and set up any offline folders or sync rules. Upgrades to DriveFish keep its saved sign-ins, offline files and settings. The earlier application is installed separately.

The new app registers for MEGA links and appears in the Sailfish share sheet as **Open MEGA link in DriveFish for MEGA** and **Upload to DriveFish for MEGA**. The upload route opens a review and destination picker before sending any file.

## Harpoon

Add `https://github.com/newuser124531/drivefish-for-mega` as the app’s release source. For the private repository, use **Settings → Access tokens** in Harpoon. Give a fine-grained GitHub token **Contents → Read-only** access to this repository. Refresh the app entry after publishing. [Harpoon documentation](https://github.com/JuhaniLehtimaeki/Harpoon)

## Report a problem

If DriveFish fails to start, close and reopen it from the launcher. If it still fails, reinstall the current RPM over the existing installation.

Open **Settings → About → Copy diagnostic report**. If saved sign-in is blocked, pull down **Settings** from the sign-in screen to reach About. Copy the report immediately after the failure and before restarting. Share the build version and the shortest steps that reproduce the issue. [Reporting guidance](../SECURITY.md)
