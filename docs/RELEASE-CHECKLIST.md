# Release checklist

Use this checklist for the **0.39.8** ARM64 release. Record the exact RPM filename and SHA-256, Sailfish OS version and device results in the feature tracker.

| Check | Acceptance |
| --- | --- |
| Package and native build | Build with the pinned ARM64 image. Inspect the package name, checksum, architecture, independent package metadata and installed files. |
| Fresh installation and upgrade | Check a fresh install and an in-place upgrade from the previous private-beta RPM. On the upgraded profile, open a saved sign-in and an offline file, and check queued transfers and sync settings. |
| Secure storage | With test accounts, check sign-in, two-factor authentication, account switching and lock and wake. Check the sign-in checkbox with MFA and with an existing offline key. Test sign-in with the checkbox unticked, and confirm or cancel removal directly from the reconnect screen. Compare the files visible in each profile. Sign out and confirm offline access. If the device prompt goes missing, save the About diagnostic report before restarting. |
| Native sharing and links | Open a public MEGA link through the Sailfish link chooser. Share a link from Sailfish Browser and multiple files from Gallery or File Browser. Repeat with DriveFish M running and confirm it returns to the existing window with the correct review. Open DriveFish M from the launcher again and confirm it returns to that window. |
| Core workflows | Exercise upload, download, conflict handling, interrupted sync, media viewing and native shares on the target device. Record compatibility limits in the feature tracker. |
| Folder picking and storage | Upload a mixed selection of at least nine files and folders. Separately interrupt a batch of at least nine files and check restoration with progress retention enabled. Download to the configured default. Configure a two-way pair on a mounted ext4 card. Relocate a vault with files, restart and verify the same files open. Test card removal and reinsertion. |
| Unattended sync | Check online and offline edits to both endpoints while the app is closed, conflict review, catch-up after wake and catch-up after the first unlock following a reboot. Observe the queue before and after reconnect. |
| Preview and typography | Read a PDF in each mode, zoom a long text file and a spreadsheet, and open a supported RAW sample. Check HEIC preview and HEVC playback on hardware with compatible codecs. Check the system-app hand-off where a preview is unavailable. Try the original MP4 and check that playback or the fallback keeps DriveFish M running. Inspect the Drive search and selection controls with Large text and icons. |
| Distribution contents | Verify the RPM notices and matching GPL corresponding source archive. Run the public release inventory check before changing visibility. |
| Publication | Verify that the tag points to the tested commit and that the ARM64 RPM has its six companion artefacts. Check the release in Harpoon. [Publication workflow](CI-RELEASES.md) |
