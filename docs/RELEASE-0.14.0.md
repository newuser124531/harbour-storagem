# MegaFish 0.14.0

**Preview** opens TXT, Markdown, CSV, TSV and log files inside MegaFish. PDF rendering uses Sailfish Office's PDF component. DOC, DOCX, ODT, XLS, XLSX, ODS, PPT, PPTX and ODP use the installed Calligra document component in read-only mode. Audio and video use Qt Multimedia and the codecs available on the phone. MegaFish stages these previews in private RAM from Drive or Offline. The file actions also offer the Sailfish app handoff.

Drive loads consecutive pages when you scroll, up to 288 entries per window. You can select up to 24 of those items. Size and colour filters scan up to 8,192 candidates. Search options can narrow the source to a folder subtree or incoming shares. Item details show the path and access information and let the owner edit the description and colour label.

Folders can be copied directly between Drive and a selected phone directory. Transfers are bounded to 256 MiB per file. Entire-folder copies use the same tree and scan limits as sync. The queue retains up to 256 jobs and the protected vault retains up to 60 history entries. A retry restarts the file. The app can pause the queue after the current file and move explicitly failed transfers to the end.

Offline storage is configurable from 512 MiB to 4 GiB. You can search offline filenames and browse saved folder trees. Choose a default encrypted copy or a separate readable sync folder according to how you want to open the files. Back up or empty the extra data before downgrading if you have exceeded an older build's storage or queue limits.

Two-way and upload-only pairs carry over. New pairs can use an existing permitted phone directory. Download-only pairs preserve local files when the cloud copy is removed. **Keep both** stores a separate local version before using the cloud copy at the original path. Camera backup can use distinct, non-overlapping phone folders, choose photos or videos, and change destination without deleting the old backup. Background sync still requires an unlocked screen and an open app.

Link import supports a separately supplied key or password. Public folder imports are limited to 48 items including the root and 12 levels. Review the destination if a folder import reports partial work or a timeout. Link passwords protect the new URL. Previously issued links are revoked by removing the public link or setting its expiry where the account supports it.

## Device checks

1. Upgrade with `devel-su rpm -Uvh` and check that remembered sign-in, offline files and an existing two-way sync pair still open.
2. Open a sample PDF, DOCX, XLSX, ODS, ODT and UTF-8 or UTF-16 TXT from Drive. Save two for offline access, enable airplane mode and open them again. Check sheet navigation, PDF pages and a local media preview with the installed codecs.
3. Scroll past the first page of a folder and select items spanning two pages. Copy or favourite the selection. Search the folder by file type and verify one result from an incoming share. Edit a disposable file's description and label.
4. Save an earlier version of a test file and confirm the current version is unchanged. Move sample files to Rubbish Bin, restore two together, and test permanent deletion with a separate disposable item.
5. Upload and download a test directory with a nested subfolder. Choose a download location. Reorder two queued transfers, complete one and restart the app to check its encrypted transfer history.
6. Configure a download-only test pair using a new local folder and check a two-way conflict using **Keep both**. Confirm that existing sync pairs continue to work in both directions.
7. Test a public folder link, a link with a separate key and a protected link. Confirm a password-protected URL and expiry using a test file and an eligible account.

For a failed device check, use **Places → Settings → Copy diagnostic report**.

Private preview for disposable MEGA accounts.
