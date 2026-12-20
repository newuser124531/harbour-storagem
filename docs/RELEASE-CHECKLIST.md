# Release checklist

Use this checklist for the **0.39.1** ARM64 release. Record device results in the feature tracker.

| Check | Acceptance |
| --- | --- |
| Package and native build | Build with the pinned ARM64 image. Inspect the package name, checksum, architecture, independent package metadata and installed files. |
| Fresh installation and coexistence | Check a fresh install and upgrade from 0.39.0. Confirm the new launcher icon, saved sign-in, offline files, queued transfers and sync settings. Check both packages remain installed if the earlier application is present. |
| Secure storage | Check sign-in, two-factor authentication, lock and wake, sign-out and offline access on a test account. Capture the intermittent missing system authentication prompt before promoting a build for everyday accounts. |
| Share and link chooser | With DriveFish closed, select it for a public MEGA link from an app that opens URLs externally. Share a link from Sailfish Browser, then share files from Gallery or File Browser. Repeat with DriveFish running and check the appropriate review opens before import or upload. |
| Core workflows | Exercise upload, download, conflict handling, interrupted sync, media viewing and native shares on the target device. Record compatibility limits in the feature tracker. |
| Folder picking and storage | Upload a mixed selection of at least nine files and folders. Queue nine files, then interrupt a direct upload and confirm the remaining files are restored. Download to the configured default. Configure a two-way pair on a mounted ext4 card. Relocate a vault with files, restart and verify the same files open. Reinsert the card and retry after testing it removed. |
| Preview and typography | Read a PDF in each mode and move through the first and last pages. Zoom a long text file and a spreadsheet. Try the MP4 that previously failed and check the fallback. Inspect the Drive search and selection controls with Large text and icons. |
| Distribution contents | Verify the RPM notices and matching GPL corresponding source archive. Review current dependency security fixes, MEGA’s API and branding terms, and applicable HEVC distribution rights. |
| Publication | Verify the tag points to the built commit. Check that the published release includes the ARM64 RPM and the six matching artefacts. Refresh Harpoon using an account with access to the repository. |
