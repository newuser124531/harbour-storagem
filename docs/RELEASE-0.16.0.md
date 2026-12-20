# MegaFish 0.16.0

Private preview for disposable MEGA accounts.

- **Uploads and transfers.** Individual uploads and queued uploads or downloads support files up to 8 GiB. MegaFish copies a large upload to a private, readable staging file in Downloads before it starts transferring. The device needs free space for that copy. The staged file is removed after the upload, cancellation or normal session teardown. After an app or device crash, check Downloads for a leftover `.megafish-upload-*` directory. A large queued upload checks the source identity and modification timestamps before copying.
- **Resume a large save.** In **Save a copy**, enable **Keep download progress**. After an interruption, save the same cloud file with the same destination and filename and enable the option again. MegaFish resumes from the last complete 8 MiB block and compares the completed file with the MEGA node’s MetaMAC before publishing it. The partial file is owner-only and readable on disk because it is an explicit export. Use **Discard saved download progress** from the save dialog to remove it. Large saved downloads without this option, uploads and queued transfers restart the file after the session ends.
- **Cloud playback.** Large audio and video files open in the built-in player. For smaller supported files, choose **Stream from MEGA** in file actions to start playing without downloading the whole file. Playback uses the phone’s multimedia backend and codecs. The preview closes when the device locks or the session ends.
- **Transfer speed.** Set upload and download caps in **Settings → Transfer speed limits**. Values are in KiB/s. Use zero for unlimited speeds. File transfers read the setting at start.
- **Sync and camera.** With automatic sync enabled, MegaFish watches local sync roots and files discovered on completed runs, then coalesces changes before syncing. The configured poll interval still checks for cloud-side changes and covers unwatched paths. Camera backup can run only while charging. A disconnect stops the backup at the next operation boundary.
- **Public links.** Browse a public folder and import one of its files or subfolders. The existing limit of 48 items per folder import still applies.
- **Other limits.** One transfer job runs at a time. Folder copy, offline storage, and sync retain the 256 MiB per-file limit. Automatic sync requires an open app and an unlocked screen.

## Device checks

1. Upgrade with `devel-su rpm -Uvh`. Reopen a remembered session, open an offline PDF and confirm an existing two-way pair still moves changes in both directions.
2. Upload a file larger than 256 MiB from the normal picker and queue a separate large upload. Compare downloaded copies from MEGA with the local source. Modify a queued source before starting and confirm the upload is refused. Test cancellation while preparing the copy and after the network transfer starts.
3. Save a large file with **Keep download progress**. Interrupt it after several blocks, then retry with the same filename and directory. Confirm it resumes and verify its SHA-256 against the source. Try an existing filename and confirm it is preserved. Use the discard action for a separate incomplete download and check that its partial file is removed.
4. Stream a large audio file and video using compatible codecs. Seek forward and backward. Close the preview and open a PDF in the same session. Confirm that locking the phone ends the stream.
5. Set a low transfer cap, transfer a test file and check the reported rate. Clear the cap and run another transfer.
6. Enable automatic sync. After the first complete run, edit an existing local file and create a file in a nested folder. Verify both sync before the normal interval. Turn on charging-only camera backup, then test with the charger disconnected, connected, and removed during a backup.
7. Open a public link with nested folders. Import one file and a subfolder into an empty Drive folder. Confirm each operation copies only the selected item.

For a failed device check, use **Places → Settings → Copy diagnostic report**.
