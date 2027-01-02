# Newuser Storage M feature tracker

Release version `1.0.11`

Reviewed on **2 January 2027** against **Newuser Storage M 1.0.11**. Feature numbers follow the original 0.13.0 list. Streaming (#40) is optional. Chat and calls (#89) remain excluded. [Changelog](../CHANGELOG.md) · [Jolla release checks](RELEASE-CHECKLIST.md)

The localisation update retains all 47 catalogues. It shortens visible controls, keeps descriptive text for assistive technology, and adapts toolbar widths to the label and font size. Check Drive, multi-select, and the transfer queue at the largest text setting on a Jolla before release.

Newuser Storage M’s platform integration covers native Sailfish link handling and sharing. Confirm both paths with the app closed and running on the Jolla before the public release.

| Scope | Implemented | Partial | Missing | Total |
| --- | ---: | ---: | ---: | ---: |
| Necessary | **81** | **3** | **0** | **84** |
| Optional | 3 | 1 | 0 | 4 |

**Implemented** means this version contains a user-facing workflow. **Partial** means a substantive part of the target remains open. **Missing** means the requested workflow is absent. Excluded #89 and release gate #90 are outside the totals.

**Verification.** Earlier versions passed two-way sync on the Jolla and host checks for isolated MP4 decoding, native share payloads, and 20-item upload batches. The 0.39.4 ARM64 RPM and release checks passed on the Mac. For 0.39.5, the patched LibRaw built on the host, reproduced the existing DNG preview, and extracted a preview from a Fujifilm X-T20 RAF. Host checks cover folder commands, selection after navigation, cancellation, partial completion across pages, and public link metadata. Encrypted cache save and reuse passed on the Jolla with 0.39.28. The 1.0.5 candidate requires ARM64 and Jolla qualification. Before release, verify that Drive and Offline can open the same JPEG with the PDF renderer loaded. Users upgrading from Storage M 1.0.0 keep the same profile. The launcher, Sailjail, Secrets, offline vault, and sync identities are distinct from the DriveFish-era prereleases. [Release checklist](RELEASE-CHECKLIST.md)

The table describes the full Harpoon build. The Harbour candidate retains the core Drive, transfer, sharing, and offline workflows, and uses Qt Multimedia and a portable photo editor. The candidate opens PDFs with a privately bundled PDF-only renderer, uses an existing Storage M passcode for verified cleanup, and omits the packaged sync timer and optional FUSE mount. The Store-specific restrictions and validation are tracked in [Build and release](CI-RELEASES.md#jolla-store).

## Necessary features

### Drive, search, and file management

| # | Target | Status | Coverage and remaining work |
| ---: | --- | --- | --- |
| 1 | Continuous scrolling in large folders | Implemented | Scroll forward or backward to load adjacent pages without switching windows. The rolling cache retains up to 288 rows. |
| 2 | Select across pages | Implemented | Press and hold to toggle a file or folder in Drive and Rubbish Bin. Retains up to 24 selected handles across scroll pages. The selection bar and pulley can add the current items without dropping selections from earlier pages. Batch operations revalidate each handle. |
| 3 | Batch actions on more than eight items | Implemented | Select up to 24 items in Drive, Photos, Videos, albums, and Rubbish Bin. Enter selection from the pulley or the three dots. Backing out of a chooser or confirmation retains the selection. After a partial batch result, unprocessed items remain selected. |
| 4 | Tappable folder breadcrumbs | Implemented | Tap an ancestor to return to it in Drive and supported shared-folder navigation. Drive and Offline use the native Sailfish page stack for swipe-back. |
| 5 | Remember sort and layout per folder | Implemented | Owned Drive folders remember sort and list or grid layout per account. |
| 6 | Filter search to files or folders | Implemented | All, Files, and Folders are available. |
| 7 | Search a folder or subtree | Implemented | Search can start in a selected Drive folder and include its descendants. |
| 8 | Search incoming shares | Implemented | Search can cover incoming shares or a selected share subtree. |
| 9 | Filter search by type, date, size, or label | Implemented | Provides category and date presets, a minimum size, and colour labels. Size and label filtering have a bounded candidate scan. |
| 10 | Set and browse colour labels | Implemented | Set a label in item details and browse it through Search options. |
| 11 | View and edit file descriptions | Implemented | Item details displays descriptions and allows editing on owned items. |
| 12 | Show full cloud path and sharing status | Implemented | Item details shows the SDK path, access or sharing status, and link status for supported items. |
| 13 | Choose what to do on a name collision | Implemented | Stop, Skip, Keep both, custom name, replace while preserving the displaced file, and merge with both copies on file collisions. The latter three apply to one clipboard item at a time. Moving a merge leaves empty source folders in place. |
| 14 | Favourite or pin multiple items | Implemented | Batch add and remove favourites. Selection actions can also save several eligible files and folders as encrypted offline copies. The batch stops at the first failure and retains completed copies. |
| 15 | Restore multiple Rubbish Bin items | Implemented | Select several and restore to their original locations or Drive. |
| 16 | Permanently delete one Rubbish Bin item | Implemented | An individual item can be permanently deleted after confirmation. |
| 17 | Empty Rubbish Bin | Implemented | A confirmed account-wide action covers items beyond the visible page. |
| 18 | Preview an earlier version | Implemented | Version history opens supported previews within the normal preview limits. |
| 19 | Save an earlier version as a separate file | Implemented | Save a separate file up to 8 GiB on the supported saved-download path. |
| 20 | Browse the full version history | Implemented | Previous and Next page through earlier versions in groups of 100. |

Source evidence [Drive browser](../qml/pages/CloudWorkspace.qml) · [Search options](../qml/pages/SearchOptionsDialog.qml) · [Paste options](../qml/pages/PasteDialog.qml) · [Version history](../qml/pages/VersionsPage.qml) · [Paging and selection bounds](../sdk/drive/views.h)

### Uploads, downloads, and transfers

| # | Target | Status | Coverage and remaining work |
| ---: | --- | --- | --- |
| 21 | Transfer files larger than 256 MiB | Implemented | Supported upload and saved-download paths handle up to 8 GiB with disk staging. |
| 22 | Resume interrupted files at byte progress | Implemented | With progress retention enabled, supported nonempty saved downloads, saved earlier versions, parallel queues, and regular sync use per-file checkpoints. With an unlocked account vault, one-shot folder copies can reopen the same destination and retain each file’s progress. Upload checkpoints require an unchanged source and a session MEGA still accepts. Private previews and encrypted offline ingestion keep their own ephemeral paths. |
| 23 | Retry when the connection returns | Partial | Running queues and eligible folder copies can recover after reconnect or relaunch. Active SDK transfers receive a reconnect signal. Each queued and one-shot folder upload records its intent after local staging and before the worker can begin the cloud upload. Interruptions before this point can retry automatically. A byte-identical cloud match can finish an interrupted upload. An inconclusive result after cloud submission was authorised still needs explicit retry. |
| 24 | Pause and resume an individual active file | Implemented | The single-file transfer path supports both. Parallel transfers have their own queue controls. |
| 25 | Reorder transfer queue | Implemented | Jobs can move to the front or the end. |
| 26 | Skip a failed job and continue | Implemented | The skip-failed setting continues past eligible failures. An uncertain write stops for review. |
| 27 | Run transfers in parallel | Implemented | Up to three eligible consecutive transfers of the same kind can run together. With progress retention enabled, each nonempty file has its own checkpoint. |
| 28 | Persist completed and failed transfer history | Implemented | The encrypted vault retains up to 60 history entries. Filter by transfers in either direction and by filename. Failed jobs also remain in the queue as applicable. |
| 29 | View details for a queued or failed job | Implemented | Shows source, destination, size, status or error, and retry or queue actions. |
| 30 | Queue more than 64 jobs | Implemented | The encrypted queue supports up to 256 jobs. |
| 31 | Upload a local folder with its tree | Implemented | Select files and folders together. Folder copies run serially and preserve the hierarchy within scan and transfer limits. |
| 32 | Download a cloud folder directly | Implemented | One-shot download writes a normal directory tree to a selected supported device location. |
| 33 | Choose a cloud destination during Upload | Implemented | Ordinary Upload can switch to an owned Drive destination without leaving the upload workflow. |
| 34 | Pick from removable storage or system providers | Implemented | The upload dialog offers shared internal storage, mounted microSD folders, and the Sailfish file picker. Sailjail limits visible internal folders. Other apps can hand off files through Sailfish Share. Provider access depends on what Sailfish and the provider expose. |
| 35 | Choose download name and destination | Implemented | Drive’s Save a copy can change the name and destination. Storage settings supply the default for new direct, queued, and folder downloads. Offline export keeps its separate Downloads workflow. |
| 36 | Configure network and bandwidth preferences | Implemented | Wi-Fi-only transfers and independent upload/download limits are available. Sync has additional network settings. |

Source evidence [Transfer queue](../src/transferqueue.inc) · [Upload picker](../qml/pages/UploadDialog.qml) · [Sailfish picker](../qml/components/SystemFilePicker.qml) · [Folder transfer](../qml/pages/FolderTransferDialog.qml) · [Save a copy](../qml/pages/SaveDownloadDialog.qml) · [Transfer limits](../qml/pages/TransferLimitsDialog.qml)

### Media, offline files, and Sailfish integration

| # | Target | Status | Coverage and remaining work |
| ---: | --- | --- | --- |
| 37 | View PDF in-app | Implemented | Tapping a PDF opens the installed Sailfish Documents page inside Newuser Storage M. Notes and highlights can be exported as a MEGA version or copy. The Harbour build opens PDFs with MuPDF, including page navigation, pinch zoom, and password entry. PDF annotation remains available in the full build. |
| 38 | Play audio in-app | Implemented | The isolated media player plays supported local or streamed audio through GStreamer. |
| 39 | Play video in-app | Partial | The isolated decoder plays supported video in-app. **Open with…** opens the video in a system handler. Verify the original MP4 and other codecs on the Jolla. |
| 42 | Load thumbnails while scrolling | Implemented | The grid updates thumbnail requests as rows enter view. It uses a rolling cache. Folder navigation remains bounded as in #1. |
| 43 | Swipe between full-screen photos | Implemented | The built-in photo preview supports swiping between adjacent eligible images. The Harbour preview displays the edit action for eligible photos. With the Sailfish Gallery component, pinch to zoom, use the arrows to browse the same images, or open Gallery’s editor for a supported photo. |
| 45 | Explicit Open with chooser | Implemented | **Open with…** in cloud and offline file actions goes directly to the system file opener. Sailfish shows a chooser for multiple installed handlers. |
| 46 | Browse Cloud Drive from Files or other pickers | Partial | Browse Drive from Files can mirror a selected cloud folder, open its local path, copy the path, and refresh it. Local mirrors work in compatible pickers with access to that path. The optional mount exposes live read-only access where FUSE and the receiving app permit it. Native registration as a live location in arbitrary stock and third-party pickers remains unavailable through documented Sailfish app APIs. |
| 47 | Search encrypted offline copies by filename | Implemented | Offline search covers filenames across saved copies and can filter by file type. |
| 48 | See offline file sizes and remaining space | Implemented | Shows per-copy sizes, vault usage, and free space on the phone and mounted cards. Select a writable folder on the phone or a mounted card to move the existing vault locally. |
| 49 | Increase offline vault capacity | Implemented | The slider uses the selected drive’s capacity and preserves a 20 GB reserve. Moves copy and verify encrypted files and the catalogue before switching locations. Separate offline-copy and individual-file limits still apply. |
| 50 | Browse the original offline folder tree | Implemented | Saved folders and files appear below full-width management rows. Folders open as a nested hierarchy and files follow the same viewer routing as Drive. |
| 51 | Save offline edits to the original cloud file | Implemented | Save photo edits and PDF annotations from the app, or choose an edit in Downloads. A new version requires an owned file, versioning enabled, and the saved revision still current. Save a copy lets you pick a separate filename and folder. Refresh the offline copy after write-back. |

**Document viewing.** Drive and Offline open supported documents in-app. DOCX and ODT previews preserve basic text styles, headings, tables, and embedded raster figures. XLSX and ODS have sheet selection, bounded grids, and a chart view for simple numeric data. Spreadsheets show stored values. Full page layout, advanced charts, and some image formats need a separate office viewer. The preview limit for these documents and Harbour PDFs is 64 MiB. Markdown, Python, LaTeX, and other supported UTF-8 or BOM-marked UTF-16 files have built-in previews up to 256 KiB, with basic Markdown formatting or syntax colouring and horizontal scrolling for source files. [Preview code](../src/sharing.inc) · [Preview privacy](../PRIVACY.md)

### Sync and camera backup

| # | Target | Status | Coverage and remaining work |
| ---: | --- | --- | --- |
| 52 | Pair an existing phone folder | Implemented | Choose an existing folder in a permitted device location. |
| 53 | Create a download-only pair | Implemented | Download-only is available alongside two-way and upload-only. |
| 54 | Sync promptly on file changes | Implemented in-app; experimental while closed | The Harbour candidate follows the configured intervals and checks all due pairs while the phone is awake and unlocked. The separate full build can watch for changes while closed. Harbour validation, launch, power, and interruption testing are pending for 1.0.7. |
| 55 | Sync with the screen locked or off | Implemented | The opted-in service can run while the phone is awake and Sailfish Secrets supplies the selected account credential without prompting. Verify lock and screen-off behaviour on the Jolla. |
| 56 | Sync after closing the app or rebooting | Implemented | The user timer now catches up after boot and wake. Once the device is unlocked, the opted-in account can sync if Sailfish Secrets supplies its credential without prompting. Restart without opening Newuser Storage M needs Jolla qualification. |
| 57 | Keep both sync-conflict versions side by side | Implemented | Keep both saves the local revision under a separate name and downloads the cloud revision under the original name. |
| 58 | Compare conflict versions before resolving | Implemented | Shows local and cloud sizes and modification times where available. Compare supported text, images, and Office text side by side in private RAM, up to 8 MiB per file. |
| 59 | Persistent per-folder log of transfers, skips, and failures | Implemented | The encrypted per-folder journal retains up to 12 runs within a 384 KiB catalogue budget per rule. Open an individual run to browse transferred, skipped, and failed paths. Totals disclose any paths omitted at the storage limit, including for older records. |
| 60 | Exceed eight sync pairs and the old tree limits | Implemented | Up to 16 rules. A scan supports up to 768 entries, 128 folders, and 24 levels. Independent SDK operation and transfer limits still apply. |
| 61 | Back up photos, videos, or both | Implemented | All three choices are available. |
| 62 | Pick another camera or media source | Implemented | A custom permitted media folder can be selected. |
| 63 | Add a second media backup | Implemented | Multiple rules can use different non-overlapping sources and destinations. |
| 64 | Retarget an existing camera backup | Implemented | Change the cloud destination for the existing rule. |
| 65 | Run camera backup only while charging | Implemented | The charging preference applies to foreground and unattended scheduling. |
| 66 | Dedicated camera history with skip reasons | Implemented | Camera history shows per-item reasons including media type, exclusions, recent changes, and already-backed-up files. Run totals include entries beyond the retained path budget. |
| 67 | View and manage other devices in Device Centre | Implemented | Pages through registered backup records in groups of 64, shows state and time, and offers pause or resume for eligible remote records. Other remote-management operations depend on MEGA and supported clients. |

Source evidence [Sync engine and history](../src/foldersync.inc) · [Conflict dialog](../qml/pages/SyncConflictDialog.qml) · [Individual sync run](../qml/pages/SyncRunPage.qml) · [Unattended worker](../src/unattendedsync.inc) · [User timer](../rpm/systemd/harbour-storagem-sync.timer) · [Device Centre](../qml/pages/DeviceCentrePage.qml)

### Sharing and public links

| # | Target | Status | Coverage and remaining work |
| ---: | --- | --- | --- |
| 68 | Open a MEGA link from another app | Implemented | Registers HTTPS handling for the main and legacy MEGA hosts and the mega scheme. The Sailfish share target accepts Browser URLs, plain text, and URI lists containing one supported MEGA link. The originating app and system decide how to invoke the handler. |
| 69 | Browse a public folder before import | Implemented | Preview and navigate files and subfolders. |
| 70 | Import an entire public folder | Implemented | Import the tree or chosen contents. Current whole-tree import is bounded to 48 items including the root and 12 levels. |
| 71 | Enter a separately supplied decryption key | Implemented | The import dialog accepts the key separately. |
| 72 | Open password-protected public links | Implemented | Supported protected file and folder links accept a password. |
| 73 | Password-protect an outgoing link | Implemented | Generates a protected URL. Any older plain link has its own revocation or expiry. |
| 74 | Set or change link expiry | Implemented | Expiry presets and clearing expiry are available subject to MEGA account eligibility. |
| 75 | Upload, rename, move, and delete in incoming shares | Implemented | Writable shares support upload and folder creation. Full access enables rename, moves between eligible folders in the same incoming share, and permanent deletion after confirmation. |
| 76 | Show owner and access on incoming share rows | Implemented | The incoming list shows the role and owner address when supplied by MEGA. |
| 77 | Notify about new shares and contact invites | Implemented | Shares and invitations trigger generic local alerts during an active session or opted-in unattended sync. Delivery while closed uses background polling and requires the phone to be awake with saved credentials available. |
| 79 | Manage over 64 direct share members | Implemented | Folder Access can page through direct members in groups of 64. |
| 80 | Create and manage File Requests | Implemented | Create, list, edit, copy, and stop active requests, including requests created by other clients. |

Source evidence [Link handling](../src/linkactivation.h) · [Cloud and share actions](../src/cloudactions.inc) · [Folder access](../qml/pages/FolderAccessPage.qml) · [Incoming shares](../sdk/drive/mega_views.h) · [File Requests](../src/filerequestgui.inc)

### Accounts and app settings

| # | Target | Status | Coverage and remaining work |
| ---: | --- | --- | --- |
| 81 | Switch between remembered accounts | Implemented | Saved profiles have separate vaults, queues, and sync rules. See [saved sign-in follow-up](#saved-sign-in) for a reported recovery issue. |
| 82 | Create a MEGA account in-app | Implemented | Create a MEGA account and paste the confirmation link from the email in-app. Sign in after confirmation. The website remains accessible from the same screen. |
| 83 | Change the password or recover an account | Implemented | Native password change supports the current password and 2FA. Native recovery validates the emailed link and recovery key before changing the password. Other recovery paths open on MEGA. |
| 84 | Enable or disable MEGA 2FA in-app | Implemented | Account security shows a setup key and accepts a rotating authenticator code to enable or disable MEGA 2FA. |
| 85 | Set a separate Newuser Storage M app passcode | Implemented | **Settings → MEGA Account and Security → App passcode** offers an optional 8–32 digit local app lock. The foreground session and previews close when it locks. |
| 86 | View and revoke other MEGA sessions | Implemented | Lists active sessions and allows individual sign-out. New sessions use the Newuser Storage M client name. On a normal close the app attempts to end its idle, unsaved password session. Verify on the Jolla. Older sessions may require individual sign-out. |
| 87 | Manage plans, subscriptions, and billing | Implemented | Shows SDK prices, the current plan and expiry, and reported subscription status, billing cycle, renewal date, and provider. Purchases and subscription changes open through MEGA, Google Play, or Apple. |
| 88 | Use a translated interface | Implemented | Includes all 47 DeejayFish language choices. Each catalogue covers 1,494 Qt messages. Use **Settings → Language** to select a language or follow Sailfish. Native-speaker review and device checks remain. |

Source evidence [Saved accounts](../qml/pages/SavedAccountsPage.qml) · [Registration and recovery entry points](../qml/pages/LiveAccountPage.qml) · [Account security](../qml/pages/AccountSecurityPage.qml) · [Local passcode](../src/apppasscode.inc) · [Cloud account](../qml/pages/CloudAccountPage.qml) · [Plans and billing](../qml/pages/PlansPage.qml) · [Language settings](../qml/pages/LanguagePage.qml)

## Optional features

| # | Target | Status | Coverage and implementation cost |
| ---: | --- | --- | --- |
| 40 | Stream cloud audio or video | Implemented | Cloud streaming remains available for supported formats and codecs. Downloaded-file playback remains available independently. |
| 41 | HEIC, RAW, and animated GIF previews | Partial | LibRaw handles supported camera RAW in the bounded helper. GIF animation keeps its size and frame limits. HEIC uses an installed Sailfish image handler. Use Open in Sailfish to hand off a file to a compatible system app when the in-app preview is unavailable. Native qualification remains pending. |
| 44 | MEGA album browsing, editing, and sharing | Implemented | Browse, create, rename, and delete albums. Add or remove photos and videos individually or in batches, manage covers, and create or revoke public album links. Verify album links with a signed-out browser. |
| 78 | Manage contacts and verify their credentials | Implemented | Manage contacts and requests, show the MEGA fingerprint, and verify it after comparing through a trusted channel. Verify the full workflow with two accounts. |

Source evidence [Image preview](../src/sharing.inc) · [Bundled image decoder](../image-preview/main.cpp) · [Albums](../qml/pages/AlbumsPage.qml) · [Contact verification](../qml/pages/ContactSecurityPage.qml)

## Excluded features and release gate

| # | Target | Scope | 1.0.0 status |
| ---: | --- | --- | --- |
| 89 | Chat, voice calls, and video calls | Excluded | **Removed in 0.21.0 and still excluded.** The app, worker, and packaging omit chat, calling, and meeting-link handling. |
| 90 | Qualify for everyday use on a primary account | Release gate | **Pending.** Confirm native installation and live account isolation, recovery, offline edits, interruption handling, permissions, and unattended sync on the Jolla. |

Source evidence [Release device checks](RELEASE-CHECKLIST.md)

## Feasibility of the gaps

| Targets | Assessment |
| --- | --- |
| #88 | DeejayFish’s language list is recorded in [languages.json](../translations/languages.json). The Qt message audit checks all shipped catalogues for missing keys and changed placeholders. Linguistic review and testing on the phone remain. |
| #22, #23 | Parallel transfers now have independent checkpoints, and one-shot copies keep an encrypted record of the destination and file outcomes. Upload checkpoint lifetime depends on MEGA. An upload interrupted during staging can retry because Newuser Storage M has yet to authorise a cloud write. The pinned SDK does not expose a server-side idempotency key or a commit-status query for this upload workflow after authorisation. A matching destination can complete the copy without another write. Other outcomes require explicit approval. [Pinned MEGA SDK API](https://raw.githubusercontent.com/meganz/sdk/8576e539c973fb718951ce7e0f36025b3f39833b/include/megaapi.h) |
| #34, #45, #46 | A picker for permitted files and a chooser for compatible handlers are feasible. Sailfish’s documented handoff can already show a chooser, depending on handlers. Sailfish documents file handoff and per-app file permissions. A live drive can be exposed where the FUSE runtime, mount permissions, and receiving app allow it. A native live location in arbitrary pickers would require a Sailfish provider API or support from each picker. [Sailfish URL and file handling](https://docs.sailfishos.org/Reference/Core_Areas_and_APIs/Apps_and_MW/URLs_and_Files/) · [Sailfish application permissions](https://docs.sailfishos.org/Develop/Apps/Application_Permissions/) |
| #54, #56 | The background service keeps an authenticated watcher during bounded awake sessions. The schedule restarts the watcher and catches up on wake. Immediate delivery during suspend depends on supported wake or push infrastructure. The pinned SDK documents Android and iOS push types, with no Sailfish type listed. A powered-off phone cannot sync. The current encrypted-home and credentials design requires first device unlock after reboot. [Sailfish data encryption](https://docs.sailfishos.org/Support/Help_Articles/Encryption_of_User_Data/) · [systemd timer wake behaviour](https://www.freedesktop.org/software/systemd/man/252/systemd.timer.html) · [Pinned MEGA SDK API](https://github.com/meganz/sdk/blob/8576e539c973fb718951ce7e0f36025b3f39833b/include/megaapi.h) |
| #87 | Native plan information is available through the pinned SDK. Subscription changes depend on MEGA and the payment channel. Subscriptions billed by a store can require management through that store. [Pinned MEGA SDK API](https://github.com/meganz/sdk/blob/8576e539c973fb718951ce7e0f36025b3f39833b/include/megaapi.h) · [MEGA recovery white paper](https://megalink.nz/SecurityWhitepaper.pdf#page=21) · [MEGA Google Play subscription information](https://play.google.com/store/apps/details?id=mega.privacy.android.app) |

All 84 necessary targets now have an implementation path in source. Three remain partial. MP4 stability and codec compatibility need Jolla verification. Retry after an inconclusive cloud write and live integration with arbitrary pickers depend on capabilities outside Newuser Storage M. Immediate sync during hardware suspend still depends on platform support. Platform, account and payment limits constrain the guarantees described above.

## Sailfish cover actions

The plus opens the upload picker with Cloud drive selected. The magnifier opens cloud search with the search field focused. Both shortcuts wait for an active, unlocked MEGA session. Verify them on the Jolla.

## Saved reconnect cache and diagnostics

On the same Jolla in 0.39.28, the first folder opened after 25.4 seconds before the cache was saved, and after 3.9 seconds with the 249,192,448-byte cache restored. The per-profile limit is 512 MiB, subject to available private RAM and storage. The app saves after the first folder and restores before starting the MEGA worker, using a background task for both.

In 0.39.29 the app can keep the loaded SDK database in private RAM across the first saved sign-in handoff. It reuses it only for the same account and saved session, and can then save the encrypted snapshot as usual. The local account identity check precedes the first listing. Quota and subscription requests run after the first folder opens. Jolla timing and handoff checks for this version are pending.

## Next version

### Usability backlog

The interaction audit used the 0.39.19 source package. The 28 Jolla screenshots show 0.39.18. The screenshots show the Office pulley opening, and the maintainer confirmed that **Open with…** launches a viewer on the Jolla.

#### Implemented in 0.39.20, pending Jolla verification

- [x] **Start multi-select from the three dots.** Put **Select item** near the top wherever selection is supported, including Drive, Photos, Videos, albums, and Rubbish. Apply the selection when the originating view becomes active. The current action can run before the back transition completes.
- [x] **Keep the selection while deciding.** Preserve the batch when the user backs out of confirmation or the album picker. Retain the items still needing attention after a partial result. Make the count and selection limit visible, with distinct controls to select all, clear the selection, and exit selection mode.
- [x] **Make the pulley contextual.** Put **Select items**, **Sort and view**, and **Refresh** directly in the pulley where they apply, including Refresh inside owned folders. Show selection actions while selecting. Preserve **Albums** in Photos and Videos and keep **Empty Rubbish Bin** in Rubbish with confirmation.
- [x] **Make the three-dot list easier to scan.** Open the item’s actions directly and put the frequent actions first. Use **Download…** for a device copy, **Share file…** for sending the file, and **Make available offline** for keeping an encrypted copy. Keep the list compact and make destructive actions distinct.
- [x] **Keep album actions consistent.** Keep **Remove from album**, **Move to Rubbish Bin**, and **Select items** easy to find on a long press. Use the same removal behaviour from the three dots. Once submitted, removal should finish after the user goes back and the original file should remain in Drive.
- [x] Offer **Remove public album link** only for albums that have a public link. Refresh the action after creating or removing a link.
- [x] Add **Rename** and **Move to Rubbish Bin** to the open folder’s **Folder actions** when the user can change it. After a successful move to Rubbish, return to its parent folder.
- [x] **Use a consistent pulley indicator.** Check Upload and Folder access on the Jolla. Both screenshots show a full-width bright bar. Use the thin idle indicator below the notch that Drive uses, with native active menu and dialog feedback.

#### Later UX improvements

- [ ] Give **Retry this file** and **Run queue** distinct behaviours. Retrying one transfer should leave the other jobs queued.
- [ ] Show the queued job’s actual download destination, including a named memory card and folder. Use the standard Downloads location for older jobs that lack a stored destination.
- [ ] Carry the result of adding files into Transfers. Show a rejection that just happened and scope later notices to the relevant transfer or operation.
- [ ] **Upload.** Label the destination **To MEGA** and show the current device folder under **From this device**. Keep the source breadcrumb visible in nested and empty folders. Put **Select this folder** beside the folder it selects and use the existing selection count in the confirmation.
- [ ] **Storage.** Keep the quota slider and add a precise way to set the value on large volumes. Display destinations as a human-readable volume and relative folder, with the full path available in details. Show the selected volume’s usable limit after the reserve.
- [ ] **State and wording.** Use **No offline files** for an empty Offline tab. Use correct folder and file plurals and omit zero counts when the other count is useful. Treat successful sign-in removal as a short-lived notice so it goes away when the user begins signing in again.
- [ ] **Sync and backup.** Group **Sync while minimised** and **Automatic sync on Wi-Fi only** under **Automatic sync** so their relationship is clear. Verify first enable, disable, and foreground handoff for **Sync while closed**.

#### Jolla follow-up for 0.39.19

- [ ] Confirm the file and folder move to Rubbish after a back swipe, including when a same-named item is already in the bin.
- [ ] Verify file link removal visibility, the first Transfers screen after a cloud refusal, and individual and batch actions in Photos, Videos, and albums.
- [x] The maintainer confirmed that **Open with…** launches a viewer on 0.39.18.
- [ ] In 1.0.7, verify the restored preview pulley in the Harbour build, including photos, text, PDFs, Office files, audio, and video.

### Saved sign-in

**1.0.7 Harbour candidate.** Reconnect offers password sign-in and directly exposes the existing Sailfish Secrets offline-key recovery. Renewing the saved session requires signing in to the matching MEGA account. Verify recovery with an existing encrypted copy on the Jolla.

**0.39.11.** Automatic sign-in after closing and reopening the app, and the thin reconnect indicator below the notch, passed on a Jolla running 5.2.0.23. A later cleanup attempt reached the device authenticator and timed out before deleting anything. The user reported recovery after a phone restart.

**Earlier permission denial.** On Sailfish 5.2.0.23, a Jolla report confirmed device-code verification followed by Secrets error 10 during removal. The app now reports this permission denial, preserves the existing profile and offline files, and offers **Start a fresh sign-in**. The app records whether Secrets specifically identified a different owner. Test successful deletion and the new reconnect pulley layout on the Jolla.

**0.39.10.** Made device-authenticator callbacks visible to Qt D-Bus. About diagnostics distinguish request errors, cancelled prompts, results using a different authentication method, and timeouts. Repeat the disposable-profile cleanup tests on the Jolla.

**0.39.9.** **Clean up saved profile** on the reconnect screen requires a fresh Sailfish security-code result. It can retry a pending removal of the selected profile. The optional switch also removes the encrypted offline files at the recorded location. Verify the prompt and protected cancellation with the app installed from the RPM on the Jolla.

**0.39.8.** The password form offers **Remember sign-in** before authentication. The reconnect screen gives direct access to **Remove saved sign-in**. Settings retains both actions. An unconfirmed Secrets write still requires a new boot before recovery. Test saving after MFA, recovering an existing offline key, and declining or confirming removal on the Jolla.

**Device follow-up open.** On 0.35.0, DriveFish M waited for a Sailfish device prompt that did not appear. **Update saved sign-in** and **Remove saved sign-in** failed or were blocked. MEGA password sign-in worked. ProMailFish on the same phone reported Sailfish Secrets `InteractionViewError` (94). The shared authentication path is under investigation. Use the About report and Sailfish system journal to identify the failing step. [Diagnostic instructions](MAINTENANCE.md#reporting-problems)

The selected account's journal reported `removing`, pending on the same boot. The journal blocks another request while an earlier mutation may still be outstanding. **LIVE REMOTE LOGOUT PASS** acknowledged the remote MEGA logout. The result of deleting the local collection remains unknown.

**Implemented in 0.36.0.** Remote sign-out marks the remote session revoked and retains the Secrets record containing the offline key. The app disables retry and removal while a mutation is pending on the same boot. After a restart, a dedicated **Unlock offline storage** action makes an authenticated read for a surviving key. Updating a saved sign-in after recovery reuses that key and preserves the encrypted files. Interrupted updates in recovery keep remote resume disabled until a new write is confirmed. Failed or timed-out requests report their operation in diagnostics.

**Implemented in 0.37.0.** **Settings → About** identifies the installed build and copies a support report without signing in. It includes the device uptime, journal state, and recent secure-storage operation results. The user reported that prompts work again immediately after a reboot and stop later. Capture a failing report before restarting the phone. The cause of the intermittent Sailfish prompt failure remains open. [Support report device checks](RELEASE-CHECKLIST.md)

- Capture the support report before rebooting and check whether the key remains after recovery.
- Verify recovery and an in-place refresh on an older saved test profile with encrypted offline copies. Test explicit removal separately on a disposable profile.

## Update history

| Date | Revision | Update |
| --- | --- | --- |
| 1 January 2027 | 1.0.0 candidate | Adopt a fresh Storage M identity, update the MEGA SDK to 10.24.0, and add a separate Harbour candidate. |
| 1 January 2027 | 0.39.29 | Reuse the in-memory file tree when saving sign-in and load account statistics after the first folder. |
| 1 January 2027 | 0.39.28 `b28aedb` | Support larger encrypted tree snapshots. Confirmed on the Jolla that a 249,192,448-byte snapshot is saved and reused. |
| 18 December 2026 | 0.21.0 `efed30c` | Recorded the required and optional scope and verified the source baseline. |
| 18 December 2026 | 0.22.0 `d9c6406` | Moved streaming to optional and updated Drive, account access, transfer, sharing, and sync coverage. |
| 18 December 2026 | 0.23.0 `428e660` | Added bulk offline saves, download reconnect, system file actions, subscription details, per-run sync activity, and a language picker. |
| 18 December 2026 | 0.24.0 `22c3386` | Extended checkpoints and upload reconciliation, added Drive mirror access, and watched sync pairs in the closed-app service. Recorded installation of the prior RPM. |
| 18 December 2026 | 0.25.0 `25c8d56` | Added per-file recovery for parallel queues and one-shot folder copies, persisted running queue state, and added account-specific Files paths. |
| 18 December 2026 | 0.26.0 `8b0b73b` | Added HEIC and RAW decoders, safer retry during local upload staging, and selectable folder mirrors in Files. |
| 18 December 2026 | 0.27.0 `695d196` | Redesigned Drive, Places, Transfers, Offline files, sign-in, settings, and the cover. Retained the platform limits recorded in #23 and #46. |
| 19 December 2026 | 0.28.0 | Implemented Quick Tabs, Drive shortcuts, Offline tools, contextual pulley menus, and clearer multi-select. Kept #23 and #46 partial. |
| 19 December 2026 | 0.29.0 | Matched the approved Quick Tabs prototype and fixed clipping and shortcut visibility reported on the phone. |
| 19 December 2026 | 0.30.0 | Restored native Sailfish Ambience, expanded appearance settings, simplified shortcuts, and made long-press toggle selection. |
| 19 December 2026 | 0.31.0 | Added both companion-app sizing presets, direct compact actions, offline tap-to-open, source previews, JPEG decoding, and a storage slider. |
| 19 December 2026 | 0.32.0 | Added SD-card vault placement and a local move, a 20 GB reserve on either volume, wrapped source previews, native video playback, and close-time preview cleanup. |
| 19 December 2026 | 0.32.1 | Changed Drive and Offline three-dot actions to a single compact list. |
| 19 December 2026 | 0.33.0 | Used larger native text, added typography measurements, and isolated playback after an MP4 crash report. In-app video remains partial pending Jolla checks. |
| 19 December 2026 | 0.34.0 | Increased action spacing and tap targets, used TubeFish sizing with Large icons by default, and added orderly cleanup for unsaved password sessions. The saved sign-in follow-up remains open. |
| 19 December 2026 | 0.35.0 | Rebranded MegaFish as DriveFish M, kept the previous app identity, and added handling for Browser link shares and legacy MEGA hosts. |
| 19 December 2026 | 0.36.0 | Preserved the offline key on MEGA sign-out and enabled device-authenticated recovery after an interrupted removal crosses a reboot. Shared Sailfish prompt diagnosis remains open. |
| 19 December 2026 | 0.37.0 | Added About with installed build details and a copyable support report available from the sign-in screen. |
| 20 December 2026 | 0.38.0 | Prepared the renamed GPL-3.0 candidate and corresponding source staging. |
| 20 December 2026 | 0.39.1 | Removed the eight-item limit from upload selection, Sailfish Share, queue admission, and upload restoration. |
| 20 December 2026 | 0.39.0 | Added mixed uploads, folder settings, and local vault moves. Reworked Offline navigation, filtering, preview zoom, and PDF controls. Added scaling for high-resolution video. |
| 20 December 2026 | 0.38.5 | Updated the launcher artwork and replaced development notices on the sign-in and recovery screens with release wording. |
| 20 December 2026 | 0.38.4 | Buffered the worker command pipe, reduced duplicate transfer updates, and documented the release and recovery workflow. |
| 20 December 2026 | 0.38.3 | Refreshed the Sailfish launcher icon across all packaged sizes with a warmer blue, white cloud-fish, and larger eye and M. |
| 20 December 2026 | 0.38.2 | Removed the demo sign-in, retired Secrets fixture, and historical build paths. Kept About diagnostics, standalone app data, and existing sharing routes. |
| 20 December 2026 | 0.38.1 | Separated app data and Secrets from the earlier app and registered the Sailfish link and upload routes under the new identity. |
| 22 December 2026 | 0.39.3 | Reused the foreground instance for native launches, retained validated upload paths and tightened release verification. |
| 22 December 2026 | 0.39.4 | Updated to MEGA SDK 10.23.0, kept RAW preview, switched HEIC to device-provided support, and added package notice and public-release checks. |
| 22 December 2026 | 0.39.5 | Patched LibRaw, recognised HEIC aliases and H.265 files, and added Sailfish signing and package evidence. |
| 23 December 2026 | 0.39.6 | Renamed the app and RPM, updated the icon and About, tightened build and prerelease staging, and reduced download queue lookups. |
| 23 December 2026 | 0.39.12 | Shortened interface copy, moved offline management into compact shortcuts above the files, and refreshed all 47 languages. |
| 23 December 2026 | 0.39.13 | Switched to Sailfish file handlers for standard documents and media, rebuilt the Offline shortcuts, and removed zoom buttons from fallback previews. |
| 23 December 2026 | 0.39.14 | Embedded installed Sailfish Documents and Gallery viewers, and routed **Open with…** directly to Sailfish. |
| 23 December 2026 | 0.39.15 | Fixed the shared signal that opens in-app document and media previews. |
| 23 December 2026 | 0.39.16 | Switched Office files to the built-in preview with a hand-off for full formatting. |
| 24 December 2026 | 0.39.17 | Added native photo editing and PDF annotation uploads as a MEGA version or copy. |
| 24 December 2026 | 0.39.18 | Moved the photo pencil, fixed the Office preview pulley, and added formatted Markdown previews. |
| 26 December 2026 | 0.39.20 | Refined pulley and three-dot actions, preserved multi-select across navigation and partial results, and added actions for an open folder. |
| 31 December 2026 | 0.39.21 | Renamed the launcher and RPM, adopted the new launcher icon, and preserved the settings, vault, and sync identities. |
| 25 December 2026 | 0.39.19 | Fixed folder moves to Rubbish, added media and album selection actions, and used link status to show public link removal. |
| 23 December 2026 | 0.39.11 | Recovered from explicit Secrets permission denials without repeated reboot requests and fixed the reconnect pulley indicator. |
| 23 December 2026 | 0.39.10 | Fixed device-code callback dispatch and recorded authentication outcomes in diagnostics. |
| 23 December 2026 | 0.39.9 | Added device-code-protected profile cleanup with opt-in offline vault deletion. Sailfish device verification remains pending. |
| 23 December 2026 | 0.39.8 | Added a sign-in checkbox and direct removal action. Device verification and the Sailfish Secrets issue remain open. |
| 23 December 2026 | 0.39.7 | Standardised the README and linked installation, screenshots, maintenance, language coverage, and compatibility documentation. |

For each new release, update the release version, source revision, affected feature rows, totals, and update history. Record a device pass only for the build and workflow that actually passed. Keep the original feature numbers and keep #90 open until the release qualification checks pass on the Jolla.

Provide a separate, versioned Markdown download alongside each release. It records the status at that release date. Update this tracker as implementation or verification changes. [Release workflow](CI-RELEASES.md)
