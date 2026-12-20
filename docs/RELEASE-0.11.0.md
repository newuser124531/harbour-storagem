# MegaFish 0.11.0

Private preview for disposable MEGA accounts.

## Transfers and sharing

- Regular uploads, downloads and supported shared files can now be up to 256 MiB, subject to available private RAM.
- In Drive, select files and choose **Queue selected files**. In the Upload dialog, use the pull-down menu to queue the chosen Downloads file. Open **Menu → Transfers → Run transfer queue**. Remembered sign-in protects the queue on disk. Reopen Transfers to resume pending jobs after relaunch. An interrupted file restarts from the beginning.
- Use **Cancel transfer** in Transfers to stop the current manual or queued file while keeping your sign-in. Use **Pause after current file** to keep pending queue items. Completion notifications omit filenames and account details.
- **Menu → Shared with me** opens incoming folders for browsing and downloading. In your Drive, use **Invite to folder** to share an owned folder by email with read-only or read-and-write access.
- Open a destination in Drive and choose **Import MEGA file link**. Paste the complete public file link including its key. Open **Version history** from a file’s actions to restore an earlier version. MEGA retains the prior current version.

## Sync and offline files

- **Set up sync** offers two-way sync, camera backup and upload-only folder backup. Under **Menu → Syncs**, set each pair’s interval, Wi-Fi requirement for automatic runs and filename exclusions such as `*.tmp, cache`.
- **Files to review** offers a choice for eligible two-way file conflicts. Keeping the local version requires MEGA versioning. Keeping the cloud version first saves the local copy to Downloads. Eligible deletions can be applied individually. The cloud copy moves to Rubbish Bin or the local copy moves to Downloads.
- Open an offline folder and choose **Export folder to Downloads** to extract its downloaded files with their directory paths. MegaFish publishes the folder after all files have been decrypted. Choose a different destination name in File Browser if that folder name already exists.
- For an encrypted file, use **Export and open**, edit the readable file in a compatible Sailfish app, and use **Save edited copy to vault** with the edited filename. The saved edit appears separately under Offline files. Its cloud version stays unchanged.

## Device checks

1. Use a disposable account to queue two small downloads and a small upload. Relaunch, unlock remembered sign-in, and run the queue. Check the files and a completion notification. Cancel an active transfer and confirm you remain signed in. Test one file between 64 and 256 MiB.
2. Open an incoming shared folder and download a file. Invite a second disposable account to a test folder. Import a public test-file link in Drive and restore a test file’s earlier version.
3. Set up upload-only backup, add a file and an excluded filename, and run sync. For two-way sync, edit a file on each side and resolve the conflict. Delete one previously synced test file and review the recoverable deletion.
4. Export an offline folder, edit a small exported file and save the edited copy to the vault. In airplane mode, open the edited copy and check that the original is still available.

Automatic sync and camera backup require MegaFish to stay open and the phone unlocked. The preview still has no byte-level transfer resumption, virtual MEGA filesystem, media streaming, or public folder-link import. [Security policy](../SECURITY.md).
