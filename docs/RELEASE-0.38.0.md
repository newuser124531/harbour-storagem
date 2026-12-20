# DriveFish for MEGA 0.38.0

Private release candidate for Sailfish OS 5.2 on ARM64. The repository is `drivefish-for-mega` and the RPM is named `harbour-drivefish-for-mega`.

- The renamed RPM replaces `harbour-megafish` during an upgrade. The launcher, executable and app data identifiers remain the same to preserve access to saved sessions and encrypted offline copies.
- The original code uses GPL-3.0. The build stages the application source, patched MEGA SDK, exact bundled library sources and build scripts alongside the RPM, with checksums and a dependency inventory.
- Installation, use, contributions and security reporting have dedicated documentation.

Close DriveFish and upgrade in place. Check a saved sign-in, open an existing offline file, inspect **Settings → About**, and test an upload, download and sync rule on the Jolla. If the system prompt stops appearing, copy the support report before restarting. [Release checklist](RELEASE-CHECKLIST.md)
