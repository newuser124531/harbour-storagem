# Release checklist

Use this checklist for the **0.39.3** ARM64 release. Record device results and the exact installed build in the feature tracker.

| Check | Acceptance |
| --- | --- |
| Package and native build | Build with the pinned ARM64 image. Inspect the package name, checksum, architecture, independent package metadata and installed files. |
| Fresh installation and upgrade | Check a fresh install and an in-place upgrade from 0.39.1. On the upgraded profile, open a saved sign-in and an offline file, and check queued transfers and sync settings. |
| Secure storage | Check sign-in, two-factor authentication, lock and wake, sign-out and offline access on a test account. Capture the intermittent missing system authentication prompt before promoting a build for everyday accounts. |
| Native sharing and links | Open a public MEGA link through the Sailfish link chooser. Share a link from Sailfish Browser and multiple files from Gallery or File Browser. Repeat with DriveFish running and confirm it returns to the existing window with the correct review. Open DriveFish from the launcher again and confirm it returns to that window. |
| Core workflows | Exercise upload, download, conflict handling, interrupted sync, media viewing and native shares on the target device. Record compatibility limits in the feature tracker. |
| Folder picking and storage | Upload a mixed selection of at least nine files and folders. Separately interrupt a batch of at least nine files and check restoration with progress retention enabled. Download to the configured default. Configure a two-way pair on a mounted ext4 card. Relocate a vault with files, restart and verify the same files open. Test card removal and reinsertion. |
| Preview and typography | Read a PDF in each mode and move through the first and last pages. Zoom a long text file and a spreadsheet. Try the MP4 that previously failed and check the fallback. Inspect the Drive search and selection controls with Large text and icons. |
| Distribution contents | Verify the RPM notices and matching GPL corresponding source archive. Review current dependency security fixes, MEGA’s API and branding terms, and applicable HEVC distribution rights. |
| Publication | Verify the tag points to the built commit. Check that the published release includes the ARM64 RPM and the six matching artefacts. Refresh Harpoon using an account with access to the repository. |
