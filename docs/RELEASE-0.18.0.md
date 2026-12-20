# MegaFish 0.18.0

Private preview for disposable MEGA accounts.

- **Transfers.** Enable **Parallel queue transfers** to run up to three consecutive uploads or downloads together. Each group is capped at 8 GiB combined. **Keep large queue download progress** uses owner-only checkpoints in Downloads for queued files over 256 MiB. Retrying checks the complete download against MEGA’s integrity value. Checkpointed jobs run individually. Uploads can pause and resume within the current session, and restart after the session ends.
- **Sync and folder copy.** Folder sync, camera backup and folder transfers accept files up to 8 GiB. A large upload needs space for a private working copy in Downloads. A large sync download needs space for staging alongside the local destination. The existing conflict and deletion rules apply. Save earlier versions up to 8 GiB from version history.
- **Offline files.** Large offline downloads arrive in bounded RAM chunks and go directly into encrypted storage. The complete file is authenticated against MEGA before the encrypted copy is committed. A file can use up to the configured offline quota, which is adjustable up to 4 GiB. Use **Export and open** for files above the 256 MiB in-app preview cap. An older version of MegaFish cannot open a vault containing files above its 256 MiB limit.
- **File Requests.** Refresh from **Places → File Requests** to include requests created in other MEGA clients. Open a request’s context menu to edit its title, display name, description, expiry, file-size limit or file-only restriction. Requests with a known local folder can also be stopped in the app. Use **Open all requests on MEGA** to stop other requests.
- **Sailfish integration.** Choose MegaFish for a supported public MEGA file or folder link, or use **Open MEGA link in MegaFish** under Sailfish Share. Review the link and destination before importing. **MEGA chat and calls** opens the official web app. Locally synced folders are available to other apps through Documents or the configured directory.

## Device checks

1. Upgrade with `devel-su rpm -Uvh`. Reopen a remembered account and check its existing sync pairs and offline files.
2. Queue three small uploads, then three downloads. Turn on parallel queue transfers and confirm simultaneous progress and correct files. Repeat with an occupied destination and check that the existing file is kept. Stop during a group and verify that unfinished entries stay in the queue.
3. Keep large queue download progress enabled. Stop a download after several blocks, relaunch MegaFish and rerun the queue. Compare the completed file’s SHA-256 with the original. Check that the progress folder is removed after publication.
4. Sync a sample file above 256 MiB in each direction and save an earlier version of such a file. Leave an unsynced edit on both sides and verify that both copies are preserved. For unattended sync, lock the awake phone and check a scheduled pair.
5. Save a sample file above 256 MiB offline. Close MegaFish, disconnect from the network and reopen the saved file using **Export and open**. Compare the SHA-256 with the original. Cancel a refresh and verify that the previous offline copy is still available.
6. Create a request on the MEGA website, refresh the list on the phone and change its title or expiry. Check the upload page from a browser signed out of MEGA. Test opening and sharing a complete public link and one with a separate key.

Use **Places → Settings → Copy diagnostic report** for GUI diagnostics. Inspect unattended sync with `journalctl --user -b -u harbour-megafish-sync.service --no-pager -n 80` on the phone.
