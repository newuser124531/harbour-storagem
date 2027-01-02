# Changelog

## 1.0.11

- Shorten Drive shortcuts, sharing tabs, selection actions, dialog buttons, and paging labels across all 47 languages.
- Let the Drive toolbar and selection bar use an extra row when longer labels or larger text need it. Allow paging and queue buttons to wrap.

## 1.0.10

- Revise file selection, transfer, sharing, account, and backup wording in all 46 translated catalogues. Translate previously English-only controls and messages, including the file picker and transfer filters.
- Check that related actions have distinct labels and commonly used interface text is translated.

## 1.0.9

- Label encrypted copies **No dispositivo** in European Portuguese. Use **Guardar na aplicação** for retaining a copy, **Carregar** for uploads, and **Descarregar** for downloads.
- Correct labels and status messages for offline files and folders across the translated catalogues, including messages that incorrectly described access as online.

## 1.0.8

- Correct search, file actions, playback, account, and synchronisation terminology across the language catalogues. Expand the European Portuguese review across interface labels and status messages.
- Fix corrupted characters and preserve the app name, date syntax, and file-exclusion examples in every language.

## 1.0.7

- Restore the preview pulley for PDFs, Office files, photos, text, and audio and video. It provides the usual Open with, download or export, and share actions where available.
- Restore password sign-in and encrypted offline storage recovery from Reconnect. An authenticated session for the original account can update the remembered sign-in using the existing offline key.
- Add opt-in closed-app sync to the Harbour candidate. It checks all due pairs at their configured cadence while the phone is awake and unlocked, using the usual network, charging, and transfer rules.

## 1.0.5

- Open the upload picker or cloud search using native Sailfish cover actions. Both wait for normal sign-in or unlock.

## 1.0.4

- Put Appearance, Language, Storage, MEGA Account and Security, and About directly in Settings.
- Combine storage and transfer preferences. Group saved MEGA accounts, remembered sign-in, and the app passcode with account controls.

## 1.0.3

- Put Preferences directly in Settings. The Settings pulley now offers **Copy diagnostic report**.

## 1.0.2

- Keep the bundled PDF libraries private so Qt uses the Sailfish font and image libraries. Check JPEG decoding before and after PDF rendering in the ARM64 build.

## 1.0.1

- Open PDFs directly in the Harbour build with a PDF-only renderer, page navigation, pinch zoom, and password entry.
- Show formatted Office text, embedded raster figures, separate worksheet grids, and simple charts from stored data. Use formatted values without running spreadsheet formulas.
- Use Sailfish’s installed codecs through Qt Multimedia in the Harbour build. Add a seek slider and release playback before clearing the private preview. Restore the photo edit button for eligible photos.
- Keep the Storage M package identity, settings, saved accounts, and encrypted vault.

## 1.0.0

- Use a fresh Storage M launcher, Sailjail identity, secure-storage collections, and offline vault.
- Update the MEGA SDK to 10.24.0 and keep its licence and build provenance.
- Add an ARM64 Harbour candidate with public Qt playback, photo editing, and the standard file chooser. Keep the full integration set in the Harpoon build.

## 0.39.29

- Reuse the loaded MEGA file tree when first saving a sign-in, keeping it in private RAM for the same authenticated session.
- Open the first folder after verifying the account, then load quota and subscription details in the background.

## 0.39.28

- Support encrypted file-tree snapshots up to 512 MiB, subject to free space in private RAM and in app storage.
- Save and restore snapshots in a background task. Cancel work before closing the vault or removing its staging directory.

## 0.39.27

- On a saved sign-in, report when MEGA verifies the session and allow the foreground file tree up to two minutes to load.
- Support encrypted file-tree snapshots up to 64 MiB and report save failure reasons in opt-in reconnect traces.

## 0.39.26

- Identify the MEGA file-tree database by its schema so separate SDK status data no longer prevents caching.
- Keep valid cached trees after transient reconnect failures and allow up to 60 seconds for the saved session to load the tree.

## 0.39.25

- Show the first folder from the cached tree as soon as it is available, then refresh the open folder once MEGA has delivered the outstanding changes.

## 0.39.24

- Create and reuse the encrypted MEGA file-tree cache by default for eligible saved sign-ins.
- Collect saved reconnect timings on demand with a one-shot cold or warm diagnostic over SSH.

## 0.39.23

- Add saved reconnect timings for Sailfish Secrets, MEGA session restoration, file-tree loading, account verification, and the first folder.
- Reuse an encrypted account-specific MEGA node cache when measurements show that file-tree loading dominated a cold reconnect.

## 0.39.22

- Refresh the repository documentation and Newuser artwork.

## 0.39.21

- Rename the app to Newuser Storage M, with Storage M in the launcher and `harbour-storagem` as the RPM name.
- Use the new cloud-and-storage launcher icon.
- Keep the existing launcher ID, executable path, saved sign-in, offline vault, and sync identities for in-place upgrades.
- Fix Qt 5.6 compilation of selection refresh after a partially completed batch action.

## 0.39.20

- Put Refresh directly in folder pulleys and use a thin idle pulley indicator in Upload and Folder access.
- Put Select item near the top of three-dot actions. Start selection when the browser is active again, preserve it when a dialog is cancelled, and keep unprocessed items selected after a batch is partly completed.
- Reorder file actions, clarify download and sharing labels, expose rename and Rubbish actions inside owned folders, and show album link removal for linked albums.

## 0.39.19

- Send moves to Rubbish before leaving the action page, and move files and folders without renaming them when another item in Rubbish has the same name.
- Select several photos or videos by pressing and holding, then add them to an album or move them to Rubbish.
- Press and hold in an album for item actions, including adding to another album, removing from this album, and moving to Rubbish. Select multiple album items from the same menu.
- Show public link removal only for items with a link, and keep earlier cloud notices out of the transfer queue.

## 0.39.18

- Move the photo editor button to the bottom right of the preview.
- Make the Office preview pulley usable from the top of the page, with a thin indicator above the heading.
- Render Markdown headings, lists, and common inline formatting in the built-in preview.

## 0.39.17

- Edit supported photos in the native Sailfish Gallery editor and annotate PDFs in Sailfish Documents inside DriveFish M.
- Upload an edit as a new MEGA version or save it as a separate file in a chosen Drive folder.

## 0.39.16

- Keep Office previews inside DriveFish M with extracted document text and spreadsheet cells. **Open with…** in the preview hands the original to Sailfish for full layout.

## 0.39.15

- Fix the preview signal for PDFs, Office files, audio, and video, so previews can open from Drive and Offline.

## 0.39.14

- Preview PDFs, formatted Office files, and photos inside DriveFish M using the installed Sailfish Documents and Gallery components. Keep built-in previews available when the components are missing.
- Send **Open with…** directly to Sailfish’s file opener in Drive and Offline.

## 0.39.13

- Open supported documents, photos, and videos with Sailfish’s file handlers from Drive and Offline.
- Replace the Offline tiles with full-width action rows above saved files and folders.
- Remove preview zoom buttons, keep indentation and long lines in source previews, and lay out spreadsheet fallback values in a grid.

## 0.39.12

- List offline folders and files directly below compact **Transfers**, **Sync and backup**, and **Offline storage** actions.
- Remove repetitive help text across the interface and apply Oxford commas in English.
- Bring all 47 translation catalogues up to date, including About and saved-profile cleanup.

## 0.39.11

- Keep the reconnect pulley below the display cutout and show a thin idle indicator.
- Report Secrets permission denials, offer a fresh sign-in, and preserve offline copies until Secrets confirms credential removal.

## 0.39.10

- Accept Sailfish device-code responses through callback slots that Qt D-Bus can dispatch. Include failure details in About diagnostics.

## 0.39.9

- Clean up the selected saved profile from the sign-in screen after Sailfish verifies the device security code. Choose whether to delete encrypted offline copies.

## 0.39.8

- Choose Remember sign-in on the password form, and remove a saved sign-in from the reconnect screen after confirmation.

## 0.39.7

- Standardise the README, installation and upgrade instructions, and maintainer disclosure.
- Add maintenance, language coverage, and compatibility guides. Reserve space for screenshots in the user guide.

## 0.39.6

- Rename the app to DriveFish M and the RPM to `harbour-drivefishm`. Use the red M on a white launcher badge.
- Retain the existing secure storage identity and recognise existing sync directories when upgrading.
- Show the built MEGA SDK version, copyright, licence, and service terms in About. Check the SDK licence in source and RPM packaging.
- Isolate build staging, verify the RPM in one offline pass, and support resumable private prerelease publication.
- Avoid repeated cloud selection and download queue scans when adding files to Transfers.

## 0.39.5

- Patch the bundled LibRaw decoder and retain previews for supported camera RAW files.
- Recognise HEIC aliases and H.265 files for preview and camera backup using the codecs available in Sailfish.
- Record Sailfish package changelogs, RPM keyring entries, and signature results during local builds.

## 0.39.4

- Update the pinned MEGA SDK to 10.23.0 and retain DriveFish M’s authenticated HTTPS policy.
- Keep the bundled RAW decoder. HEIC viewing uses the image support available in Sailfish.
- Check the licence notices during package verification and add a preflight for publishing the tested RPM.
- Recognise the versioned licence directory used by Sailfish RPMs.

## 0.39.3

- Reuse the open DriveFish M window when launched again and keep native Sailfish link and file sharing in the foreground app.
- Keep validated local file paths throughout an upload and use the packaged version in About and diagnostics.
- Verify native build metadata and the published release state. Refresh installation, architecture, and release documentation.

## 0.39.1

- Remove the eight-item limit for Drive uploads, Sailfish Share, and restored upload batches. The Transfers queue keeps its existing 256-job capacity.

## 0.39.0

- Select files and folder trees together for upload. Browse shared phone storage and mounted memory cards.
- Choose default download and sync folders, and move encrypted offline storage to a chosen folder.
- Open Offline from Drive. Filter offline files and transfer history, use larger icons and selection controls, and add pictures to albums.
- Zoom text, source, and Office previews. Read PDFs in continuous or single-page mode with larger page controls.
- Scale high-resolution video frames in the isolated decoder and offer Sailfish playback if decoding fails.

## 0.38.5

- Use the approved launcher icon with the larger white cloud-fish and MEGA badge.
- Remove the test-account notice from sign-in. Use plain-language sign-out and startup messages, with technical details in the application log.

## 0.38.4

- Read worker commands in blocks and update the transfer display when its values change.
- Publish private releases from verified local artefacts with changelog notes and recovery for interrupted draft uploads.
- Document the app, worker, and sync boundaries and the Mac-to-Harpoon release workflow.

## 0.38.3

- Refresh the Sailfish launcher icon with a warmer blue background, a white cloud-fish, a larger eye, and a larger M in the MEGA badge.

## 0.38.2

- Remove the demo sign-in, the retired diagnostics panel, and its test worker. Settings → About still copies a support report.
- Use DriveFish M names for installed helpers, MEGA clients, and build settings. Keep existing DriveFish M sign-ins, offline vault, and transfer checkpoints.
- Use the pinned native build for local builds and private release artefacts. Keep the full feature tracker with each version.

## 0.38.1

- Install DriveFish M with its own sign-in, offline storage, transfer queue, and sync rules.
- Register the Sailfish upload and link routes under the DriveFish M identity and accept public links from `mega.app`.

## 0.38.0

- Prepare the private DriveFish M release candidate.
- License the original application under GPL-3.0 and stage the corresponding source with the RPM.

## Earlier development

- 0.37.0 added app version and support diagnostics to About.
- 0.36.0 preserved the offline encryption key after remote sign-out and improved recovery of interrupted secure-storage operations.
- 0.35.0 introduced the DriveFish M name, icon, and Browser share support.
- 0.33.0 isolated video decoding in a separate process. 0.32.0 added SD-card vault storage and local vault moves.
- The [feature tracker](docs/FEATURE-TRACKER.md) records the full feature history and device validation.
