# Changelog

## 0.38.0

- Prepare the private DriveFish for MEGA release candidate under the new repository and RPM name.
- Preserve the application identity and replace the previous package during an in-place upgrade.
- Use GPL-3.0 for original code and stage the corresponding project, SDK and library sources alongside the RPM.
- Add British English installation, usage, privacy and release documentation.

## 0.37.0

- Add **Settings → About** with the app version, exact RPM build, Sailfish OS version, architecture and Qt version.
- Copy a support report from About or the Settings pulley, including uptime, device lock state, and recent secure-storage results with timestamps. The report is available from the sign-in screen.

## 0.36.0

- Preserve the offline encryption key when a saved MEGA session is signed out. Unlock its offline files through Sailfish and save a new MEGA session with the same key.
- Allow a foreground vault unlock after an interrupted removal has crossed a reboot, provided the original key is still available.
- Explain when recovery requires a restart and report secure-storage mutation failures and timeouts in diagnostics.

## 0.35.0

- Introduce the DriveFish for MEGA display name and the Sailfish cloud-fish icon, with a separately editable red M badge.
- Preserve the existing package and profile identity through the rebrand.
- Receive Browser URL shares and normalise legacy MEGA host links through the existing import review.
- Retain the upload share method, including multi-file selection and destination confirmation.

## 0.34.0

- Give the Drive and Offline three-dot actions larger tap targets, more space and slightly larger icons and labels.
- Use the TubeFish sizing scales with Large as the default icon size. Keep independent text, icon and spacing controls.
- Shorten the sync and public-link actions.
- Use the MegaFish name for new MEGA sessions and attempt to end an idle, unsaved password session on normal exit.

## 0.33.0

- Use Sailfish's Medium text size for file names and three-dot action labels, and Small for supporting text. Keep the existing appearance presets.
- Decode audio and video in a separate process. Retry video with the system decoder selection if software playback fails before the first frame.
- Report native typography and playback outcomes in the journal for device testing.

## 0.32.1

- Show three-dot actions as a single list of compact, full-width rows in Drive and Offline.

## 0.32.0

- Choose phone or SD-card storage for the encrypted vault. Both preserve 20 GB of free space. The vault moves locally and its encrypted copy is verified before the original is retired.
- Wrap source previews, add native GStreamer video playback with a Qt Multimedia fallback, and remove private preview data when a viewer closes.

## 0.31.0

- Choose the TubeFish or DeejayFish size presets. Compact reduces file-row height and arranges actions in two columns.
- Open Actions directly from the overflow button. Limit filenames to three lines in Drive and Offline, with full names in Actions and Details.
- Open supported offline files with one tap. Browse saved folder hierarchies and use explicit Open with for external handlers.
- Preview source and markup with syntax highlighting and check JSON syntax. Accept high-resolution JPEGs with scaled decoding, and declare the Qt Multimedia playback dependencies.
- Set offline capacity with a slider. Report free space on the phone and mounted SD cards and leave a 20 GiB reserve on the vault volume.

## 0.30.0

- Follow the system Sailfish Ambience by default. An existing Fjord preference now follows Sailfish. Plain remains selectable.
- Choose text size, icon size, list density, native or outline icons and the default Drive view in Appearance. The size and spacing settings have a live preview and reset.
- Press and hold a Drive item to select or deselect it. Use the overflow button for file actions. Simplify shortcuts and reduce the visual weight of the tab and selection bars.

## 0.29.0

- Match the Quick Tabs prototype with the Fjord background, filled shortcuts and outline icons.
- Keep Drive shortcuts visible when Photos becomes a tab. Settings spans both columns in that layout.
- Place the Offline tools above saved items and put storage usage below them. Open offline search from the pulley.
- Keep section headings inside the page, wrap long filenames and make selected items visibly distinct.

## 0.28.0

- Open Drive and Offline from the bottom bar. Enable Photos in Settings to give it a tab.
- Put collections and Settings on Drive, and keep transfer queues, sync and backups under Offline.
- Select items from list and grid menus. Use Select all, Clear selection and Actions from the selection bar or pulley menu.
- Use different pulley menus for Drive, sharing, media, Rubbish Bin, transfers and sync.
- Restore each tab's browsing path through the native Sailfish page stack.

## 0.27.0

- Put Search, Upload and the list or grid switch together in Drive. Use native context menus for file actions and pull-down menus for folder commands.
- Group account storage, collections, sharing and on-device tools under Places. Use Sailfish back navigation from the Drive shortcuts.
- Separate the transfer queue and history, show upload or download progress and add an offline storage meter.
- Group transfer and sync preferences on their own pages. Show generic activity and progress on the Sailfish cover.
- Update all 47 language catalogues and retain the feature tracker’s two platform limitations.

## 0.26.0

- Preview HEVC-based HEIC and supported camera RAW files with isolated decoders. Continue to animate eligible GIFs.
- Record each queued or folder-copy upload as eligible for cloud submission only after local staging. Give live SDK transfers a retry signal when the network returns.
- Choose and refresh individual Drive folder mirrors in Browse Drive from Files.

## 0.25.0

- Keep per-file checkpoints for parallel transfers, one-shot folder copies and saved earlier versions.
- Restore a running queue after relaunch. Check uncertain uploads against the cloud before another write.
- Open or copy paths for local Drive mirrors and account-specific live mounts from Sync and backup.
- Translate the new controls in all 47 shipped languages.

## 0.24.0

- Keep transfer checkpoints for eligible direct uploads, regular folder sync and camera backup. Resume saved downloads in nested Drive folders after relaunch.
- Verify the content of an uncertain queued upload at its cloud destination before offering a retry.
- Open Drive from Files through a download-only mirror or an available read-only mount.
- Watch for local and MEGA changes during opted-in unattended sync while the phone is awake.
- Translate the new controls in all 47 shipped languages.

## 0.23.0

- Resume eligible downloads on reconnect and keep the queue’s reconnect intent in the account vault.
- Add the Sailfish upload picker, Open with actions, local mirror access and bulk offline saves.
- Browse detailed encrypted sync history and catch up on scheduled sync after boot and wake.
- Show MEGA subscription and renewal information with provider-specific management links.
- Select an app language in Settings or follow the Sailfish language.

## 0.22.0

- Scroll through large folders and keep batch selections as pages enter and leave the cache.
- Use a custom paste name, replace a file while preserving the previous file, or merge matching folders and keep both files on collisions.
- Create and confirm a MEGA account, recover with a MEGA recovery key, and view MEGA plan pricing.
- Move items between eligible folders within the same incoming share. Browse more Device Centre records.
- Compare supported conflict files privately, expand encrypted sync history, and react to cloud folder changes during an authenticated session.
- Keep checkpoints for eligible downloads of any non-zero size, retry eligible interrupted transfers when the connection returns, and poll share and invitation alerts during opted-in unattended sync.

## 0.21.0

- Remove chat, calls and meeting-link handling from MegaFish.
- Add folder breadcrumbs, saved per-folder views, paste collision choices, upload destination selection and microSD uploads.
- Page version history and share members, and show owner and access on incoming shares. Add album links, contact verification and Device Centre.
- Swipe through photos, animate GIFs and use supported device image codecs for additional formats. Save an offline edit as a new cloud version.
- Retry eligible queued downloads after a connection loss, show new share and invitation notifications during an active session, and extend sync capacity and history.
- Add password change, two-factor setup, a separate app passcode and a partial European Portuguese catalogue.

## 0.20.1

- Remove Calligra integration. Open DOCX, ODT, XLSX, ODS, PPTX and ODP directly in the built-in reader.
- Open legacy DOC, XLS and PPT through the Sailfish system file handler.

## 0.20.0

- Read DOCX, ODT, XLSX, ODS, PPTX and ODP text and cell values in Drive and Offline when Calligra is unavailable.
- Permanently delete one earlier file version from version history.
- Open a MEGA meeting invitation from Places or Sailfish Share. Open the chat window in the browser if needed.

## 0.19.1

- Build the standard RPM with FUSE disabled and reject FUSE runtime requirements during package verification.
- Keep the read-only Cloud Drive mount available through an explicit local build option.

## 0.19.0

- Keep encrypted byte progress for queued uploads. Reopen MegaFish and rerun the queue to continue an unchanged source while MEGA still accepts the upload session.
- Stop File Requests created on this phone or in another MEGA client.
- List chats and upcoming scheduled meetings, and archive and unarchive chats. Open messaging and calls in a separate Sailfish WebView session.
- Optionally mount a read-only Cloud Drive through the MEGA SDK with FUSE.

## 0.18.0

- Start up to three consecutive queue uploads or downloads together. Retry large queued downloads from verified checkpoints.
- Sync and copy files up to 8 GiB. Download earlier file versions up to 8 GiB.
- Keep files up to the configured encrypted offline quota using streamed authentication and encryption for large files.
- List and edit active File Requests, including requests created on other clients.
- Open MEGA links from Sailfish Share or from the system link chooser. Open MEGA chat and calls in the browser.

## 0.17.0

- Remember multiple accounts and switch between them. Each account keeps its own encrypted offline files, sync pairs and transfer history.
- Create an upload link for an owned Drive folder. Check, copy and stop requests created in MegaFish, and open the MEGA website to manage other requests.
- Inspect active MEGA sessions and sign out other devices.
- Opt in to scheduled sync for the selected saved account while the phone is locked or the app is closed. Sync still follows interval, Wi-Fi and camera charging settings.

## 0.16.0

- Upload files up to 8 GiB from the phone or Sailfish Share. Queue uploads and downloads up to the same size.
- Keep download progress when saving a large file. Resume at the last complete block and verify the completed file before publishing it.
- Stream cloud audio and video inside MegaFish and seek when the device codec supports it.
- Set download and upload speed limits.
- React to changes in local sync folders while automatic sync can run. Restrict camera backups to charging.
- Import selected files or subfolders from a public folder link.

## 0.15.0

- Save individual cloud files up to 8 GiB to a selected phone directory. Publish the completed file without overwriting an existing file.
- Pause and resume an active upload or download from Transfers.
- Browse and manage MEGA albums, add files, remove entries and change the cover.
- Browse public files and folders before importing. Accept a separate decryption key or link password.
- Create folders and upload to writable incoming shares. Rename items with full access.
- Manage contacts and pending invitations and read account notifications.

## 0.14.0

- View PDFs, Office documents, audio and video inside MegaFish through installed viewer components. Open UTF-8 and UTF-16 text privately.
- Load additional Drive pages in place and select up to 24 items across the loaded pages. Search by location, item type, file category, modification date, minimum size, colour label and description.
- Edit file descriptions and labels, preview or save earlier versions, restore multiple items, and permanently delete items from Rubbish Bin.
- Choose where to save files, copy entire folders, reorder or retry queued transfers, and retain transfer history in encrypted offline storage.
- Search offline files, browse saved folder trees and choose an offline storage limit.
- Sync an existing phone folder, configure download-only pairs, preserve both copies in a conflict, and review sync history. Configure camera backup sources, destinations and media types.
- Import file and folder links with separate keys or passwords, set link expiry, and copy password-protected links.

## 0.13.0

- Refine Drive controls, file rows, dock and segmented navigation with Sailfish Ambience and larger-text support.
- Copy or move up to eight selected files and folders from a Drive page. Show the destination action and report partial completion.
- View incoming and outgoing shares and active public links. Invite members, change roles or remove access, and copy a public link and key separately.
- Browse Downloads, Documents, Pictures, Videos and Music. Upload multiple files immediately or add them to the protected transfer queue.
- Put queue controls in the Transfers view and add transfer details, an open-cloud-folder shortcut for sync pairs, and image zoom.

## 0.12.1

- Open Offline files from the sign-in screen and unlock the vault through Sailfish device authentication.
- Keep local vault unlock independent of MEGA reconnect and explain a locked vault or an account mismatch.
- Make storage diagnostics available from Offline files and log only the Secrets and vault stage markers.

## 0.12.0

- Open directly to Cloud drive with visible Search and Upload, and quick access to Offline, Transfers and Places.
- Follow Sailfish Ambience by default and add larger file text, folder sections and grid thumbnails.
- Use contextual item menus, a Details page, transfer queue and history views, and a cloud folder picker for camera backup.
- Offer retry and password recovery for saved sign-in without deleting the saved record.

## 0.10.2

- Open the shared upload review automatically and resume it after signing in.
- Confirm the selected cloud folder with a visible Upload here button.
- Keep the upload result and shared-file errors visible in the same view.

## 0.10.1

- Let Sailfish Share launch MegaFish and pass files to it.
- Accept plain text as a pending upload and stage it in private RAM.

## 0.10.0

- Make remembered sign-in settings accessible in every session state.
- Add two-way folder sync, optional camera backup and unlocked background scheduling.
- Receive files through the Sailfish Share menu and send files or MEGA links.
- Show photo and video thumbnails. Preview supported encrypted offline files in RAM.

## 0.9.1

- Use Sailfish page navigation for nested folders, search, favourites, recents and rubbish.
- Try prompt-free remembered sign-in and open completed transfers from the activity list.
- Save files and nested folders in an encrypted offline vault and refresh them from MEGA.
- Consolidate Drive actions and account storage information.

## 0.9.0

- Safe-area-aware Editorial Home, Drive, Media and Menu; optional Sailfish ambience, density and list/grid preferences.
- Real account and quota information, modification dates, folder counts, favourites and grouped item actions.
- Explicit remembered session through Sailfish Secrets, local suspension, unlock and recovery.
- Transfer activity screen and improved navigation; existing disposable-account and transfer boundaries remain.
- Add authenticated streaming vault envelope and corruption/rollback regression tests (not yet exposed as offline access).

## 0.8.1

- Repair invalid QML component separators that prevented startup.
- Validate all packaged QML with Qt 5.6 before release, and provide visible startup/workspace error states.
- Keep the sign-in form independent from the authenticated workspace.

## 0.8.0

- Direct sign-in and short app-switch retention; observe screen-off and touch-lock independently.
- Neutral theme-aware surfaces, icon-based navigation, compact action header and improved file rows.
- Open downloaded files through system viewers.

## 0.7.0

- Replace the trial landing page and button-heavy browser with direct sign-in, a native list, compact navigation, contextual dialogs and settings.
- Cut/copy and paste into browsed cloud folders; download directly from search, favourites, recent files and photos.
- Preserve generic diagnostics, foreground-only sessions and the 64 MiB transfer boundary.

## 0.6.0

- Compact native file rows with contextual menus and expandable actions.
- Live transfer progress and speed, 64 MiB bounded transfers and extended deadlines.
- Preserve foreground-only sessions, private memory staging and recoverable cloud mutations.

## 0.5.0

- Add scoped cloud-wide search, favourites, recent files and photo browsing.
- Add folder sorting, copy, eight-item rubbish moves and explicit rubbish restoration.
- Streamline the cloud workspace and move synthetic diagnostics under advanced controls.
- Build fresh native ARM64 private prereleases through GitHub Actions.
- Retain the disposable-account policy, foreground session boundary and bounded transfers.

## 0.0.4.2

- Add guarded rename, move within the displayed directory or to its parent, and move to the MEGA Rubbish Bin.
- Require explicit selection and refresh after acknowledged mutations. No permanent deletion.
- Preserve the disposable-account boundary and existing permissions.

## 0.0.2.1

- Build a fixed diagnostic SDK worker against the retained native SDK objects; preserve the old artifact and pin the new one after offline tests.
- Add logged-out SDK initialisation, one public SDK request, and an independently observed noninteractive lock test.
- No account credentials, local SDK cache or additional runtime permissions.

## 0.0.2 — native SDK runtime diagnostic

- Stage and package the exact developer-built, hash-pinned AArch64 SDK offline probe.
- Execute the helper asynchronously from the UI, without new permissions or credentials.
- Replace MEGA website HEAD with public API endpoint GET; preserve TLS rejection.
- Collect upstream notices and record SDK artifact provenance; preserve successful build recipes.
- Full SDK initialisation, SDK networking and authentication remain pending.

## 0.0.1.2 — NordPassFish-informed storage correction

- Unique alphanumeric collection names and explicit foreground authenticated operations.
- Persistent public-fixture recovery journal, boot marker and single-flight watchdog.
- Correct private publication remote registration and pin intended account.
- No credential access; target validation pending.

## 0.0.1.1 — diagnostic refinement

- Decode Secrets result codes using target enum values and report advertised plugin identities.
- Use the documented SQLCipher plugin explicitly only if discovered; keep owner-only device-lock relock and no insecure fallback.
- Add independent Sailfish HTTPS control check, TLS diagnostics and a 30-second deadline.
- Replace sfdk tooling with the established Docker build path and Harpoon prerelease workflow.
- Correct RPM changelog and description lint issues.

## 0.0.1 — diagnostic foundation

- Native Qt/Sailfish Silica diagnostic page and cover, provisional MegaFish launcher icon.
- Sailjail identity and minimal permissions (`Internet;Secrets`).
- Read-only plugin discovery and explicit disposable encrypted collection round trip, comparison and cleanup.
- Bounded asynchronous requests, late-result handling and stop-after-current-request semantics.
- Explicit HTTPS website reachability check with certificate validation and bounded timeout.
- Official SDK release pin and independent AArch64 compile/link probe using an offline API function.
- Source checks, target/device selection, RPM provenance and private GitHub publication tooling.
- Threat model, porting notes and manual acceptance tests.

The initial 0.0.1 release did not implement SDK integration, account access or cloud operations.

## 0.0.3 (synthetic account preview)
- Native account UI, bounded synthetic worker protocol and encrypted demo session persistence, restoration and cleanup.
- Package the previously qualified hardened public-only SDK; no real login or MEGA account data.

## 0.0.3.1 (account and read-only drive preview)

- Require process-start acknowledgement before dispatching the first pipe command; distinguish failure categories and validate terminal acknowledgements against successful exit.
- Stop the public demo worker before device authentication and resume bounded storage continuation only in the active foreground.
- Add folder navigation, empty-directory handling and bounded paginated metadata frames, cleared on backgrounding. Compile-check the actual MEGA read-only SDK adapter without enabling real login.

## 0.0.3.2 (disposable graphical account trial)

- Add real native sign-in and MFA, read-only folder navigation, and server-side logout for disposable accounts.
- Require volatile cache and process hardening, and terminate the worker when the app loses foreground.
- Preserve synthetic storage workflow; no real session persistence or file mutations.
- Stage the separately built worker only after source and ELF evidence checks.

## 0.0.3.3 (trial navigation correction)

- Expose the MEGA trial from the landing page and pull-down menu, independent of the public demo state.
- Suspend an idle synthetic worker before live sign-in; retain existing recovery metadata and block overlapping demo operations.
- Identify process-protection, volatile-cache and worker-start failures without account data. Reuse the existing live-worker pin.

## 0.0.4 (bounded file downloads)

- Add single-file native MEGA downloads from the current directory page.
- Stage transfers in private RAM-backed storage; publish completed files to Downloads without overwriting.
- Add readable file sizes, per-file download actions, failure reporting and an explicit cancellation path.
- Preserve existing authentication, foreground termination and disposable-account restrictions.
- Pin a new worker artifact independently of previous releases.

## 0.0.4.1 (bounded uploads and folder creation)

- Upload an explicitly selected top-level file from Downloads using a private bounded snapshot.
- Create a folder in the currently displayed cloud directory.
- Refuse existing names observed before cloud writes; confirm the returned node and refresh the directory.
- Retain the disposable-account policy, existing permissions and separate artifact pin.
