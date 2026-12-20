# Installation and updates

DriveFish targets Sailfish OS 5.2 on ARM64, initially the Jolla Phone (2026). See the [release checklist](RELEASE-CHECKLIST.md) for validation status.

Download the `harbour-drivefish-for-mega-…aarch64.rpm` and its SHA-256 file from [DriveFish releases](https://github.com/newuser124531/drivefish-for-mega/releases). Verify the checksum before installing. On a phone with Developer Mode, use `devel-su rpm -Uvh <path-to-rpm>` after closing the app.

The new RPM replaces `harbour-megafish` in the upgrade transaction. The launcher and app identity remain the same so the saved-account journal, Sailfish Secrets collections and encrypted vault use their existing paths. Upgrade over the old installation. After upgrading, check a saved sign-in and open a previously saved offline file before changing storage settings.

## Harpoon

Add `https://github.com/newuser124531/drivefish-for-mega` as the app’s release source. Private releases need repository access. The [Harpoon project](https://github.com/JuhaniLehtimaeki/Harpoon) documents repository access and pre-release discovery.

## Report a problem

Open **Settings → About → Copy diagnostic report**. If saved sign-in is blocked, pull down **Settings and diagnostics** from the sign-in screen to reach About. Copy the report immediately after the failure and before restarting. Share the build version and the shortest steps that reproduce the issue. [Reporting guidance](../SECURITY.md)
