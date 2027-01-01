# Installation and updates

Newuser Storage M targets Sailfish OS 5.2 on ARM64. Look for **Storage M** in the launcher. The RPM is named `harbour-storagem`. [Compatibility](COMPATIBILITY.md)

## Harpoon

1. Download Harpoon from its [GitHub Releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases). On an ARM64 phone running Sailfish OS 5.2, choose the `sfos5.1.aarch64.rpm` build. Open the download to install it. Sailfish may ask you to allow installation under **Settings → Untrusted software**. [Harpoon installation guide](https://github.com/JuhaniLehtimaeki/Harpoon#installing)
2. Open Harpoon and pull down to choose **Add app**. Enter `https://github.com/newuser124531/harbour-storagem`.
3. Open the entry and choose **Install** or **Update**. Enable prereleases in the entry’s settings to see test builds.

For private releases, add a fine-grained GitHub token under Harpoon’s **Settings → Access tokens**. Restrict it to this repository with **Contents → Read-only** access. If your Harpoon entry still uses the old repository address, use `newuser124531/harbour-storagem` for future updates. [Fine-grained tokens](https://docs.github.com/en/authentication/keeping-your-account-and-data-secure/managing-your-personal-access-tokens#creating-a-fine-grained-personal-access-token)

## From GitHub

1. Download the `harbour-storagem-…aarch64.rpm` and the companion file ending in `.rpm.sha256`. [Newuser Storage M Releases](https://github.com/newuser124531/harbour-storagem/releases)
2. Verify the RPM checksum using the companion file. On a Mac, open Terminal in the download folder and run `shasum -a 256 -c 'downloaded-file.rpm.sha256'`, substituting the actual checksum filename.
3. Open the verified RPM from Sailfish downloads to install it. With Developer Mode, you can also run `devel-su rpm -Uvh <path-to-rpm>` on the phone.

For the first upgrade from DriveFish M, close the app and install the new RPM over the existing one. If Harpoon offers the upgrade, use it. If the package name change prevents Harpoon from offering it, download the RPM and upgrade with `devel-su rpm -Uvh <path-to-rpm>`. Open **Storage M** and check saved sign-in, offline files, and sync. If saved sign-in fails, copy the report from **Settings → About** before attempting recovery. [Release checklist](RELEASE-CHECKLIST.md)

## After installation

Open Newuser Storage M and sign in to MEGA. Use **Settings → About** to check the installed version. If you hit a problem, use **Copy diagnostic report** before restarting. [User guide](USER-GUIDE.md) · [Reporting problems](MAINTENANCE.md#reporting-problems)
