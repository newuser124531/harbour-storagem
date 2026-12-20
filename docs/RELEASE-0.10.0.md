# MegaFish 0.10.0

Private development preview for disposable MEGA accounts and sample files.

## Remembered sign-in and encrypted offline files

Open **Settings → Remember sign-in**. The page shows whether a sign-in is saved and offers the actions available at the time. After signing in, tap **Save this sign-in** and confirm. A saved session protected by an older policy may need to be removed and saved again before encrypted offline storage becomes available. Removing the saved credential also removes access to the encrypted copies tied to it.

In Drive, choose **Make available offline** for a file or folder. In **Menu → Offline files**, select a file to preview supported images and text in private RAM. **Export and open** or **Export and share** saves a readable copy in Downloads for other Sailfish apps. An existing Downloads file keeps its name and contents.

## Folder sync and camera backup

Open a cloud folder in Drive and use the pull-down menu to **Set up sync**.

- **Two-way sync** pairs it with a folder under **Documents/MegaFish**. Find the exact path in **Menu → Syncs**. Add or edit sample files on either device or cloud side, then tap **Sync now**. Cloud replacements require file versioning to be enabled on the MEGA account.
- **Camera backup** copies new photos and videos from the Camera folders in Pictures and Videos into the selected cloud folder. It leaves local photos in place and skips files that may still be recording.
- **Make available offline** remains the encrypted download-only option for files and folders.

Files changed independently on both sides appear under **Files to review**. MegaFish keeps both copies. It does not propagate deletions. Use the local and cloud folders to resolve a difference, then run sync again. The per-file cap is 64 MiB and a sync run is limited to 384 entries and 64 folders.

In **Settings**, enable **Automatic sync** for a check every 15 minutes. Optionally enable **Sync while minimized** or restrict automatic checks to Wi-Fi. The app must remain open. Display off or touch-lock ends the worker and clears the vault key. **Menu → Syncs** allows pausing a pair or stopping the current run after its current operation.

## Sharing and media

From Documents, Gallery or File Browser, use **Share → Upload to MegaFish**. Open a cloud folder in Drive and confirm **Upload shared files here**. The preview accepts up to eight readable files at once from permitted internal user directories. It stops at a refused upload. With remembered sign-in, the remaining selection is checkpointed in the encrypted vault and can be resumed from the original cloud folder after relaunch.

Item actions can send the file through Sailfish Share, or create, copy, share or remove a public MEGA link for a file or folder. Creating a public link grants access to anyone who receives it. File sharing saves a readable copy to Downloads. Cloud and downloaded files can be opened with the registered Sailfish viewer. In **Media**, switch between Photos and Videos. MegaFish shows MEGA thumbnails where the corresponding file has one.

## Device checks

1. Sign in, open **Settings → Remember sign-in**, save it, then close and relaunch. Check the saved state and test the unlock action. Repeat after locking and unlocking the display.
2. Save a sample folder offline. Enable airplane mode, relaunch and open a text or JPEG file in MegaFish. Open a PDF using **Export and open**.
3. Share two small local files from Gallery or Documents to MegaFish. Pick the destination in Drive and verify both files arrive. Share a cloud file to a system app. Create, open and remove a sample folder's public link.
4. Pair a small folder with Documents. Add a file on each side and run sync. Edit one file on each side separately and run it again. Edit the same file independently on both sides and verify that both versions survive and the file appears under **Files to review**.
5. Set up camera backup with a sample folder, take a photo, wait at least 30 seconds and run it. For automatic sync, leave MegaFish minimized with the screen unlocked, then lock the display and verify sync pauses.
6. Open Photos and Videos and verify the native item actions from a thumbnail. Copy a diagnostic report from Settings for any failure.

Sync while the app is closed or the device is locked, a virtual MEGA drive inside Documents, general persistent download and upload queues, larger or resumable individual transfers, and direct folder invitations remain outside this preview.
