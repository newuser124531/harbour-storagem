# MegaFish 0.19.0

Private preview for disposable MEGA accounts.

- **Queued upload resume.** Turn on **Keep queued upload progress** under Settings. An interrupted queued upload keeps its confirmed chunks in an encrypted, account-bound checkpoint. Retry with the same source file, folder and name. The source must be unchanged and MEGA must still accept the original upload session. Checkpointed uploads run one at a time. MegaFish recreates its private working copy in Downloads on each attempt. A later successful upload or removal from the queue clears the checkpoint.
- **File Requests.** Refresh **Places → File Requests**, hold a request and choose **Stop file request**. MegaFish verifies the request's active page and its current target folder with MEGA before removing it. This also applies to a request created on the web or another phone.
- **Cloud Drive mount.** Build with FUSE support and use the read-only mount from a normal-user terminal. It exposes live Cloud Drive files to applications that can read the mount path. It uses a separate MEGA sign-in and runs until you disconnect it. FUSE support depends on the builder's official packages and access to `/dev/fuse` on the phone.
- **Chat and meetings.** **Places → MEGA chat and calls** shows active and archived rooms, direct contacts when available, and forthcoming scheduled starts. Hold a room to archive or unarchive it. Opening a room uses a separate Sailfish WebView window for messages and calls, with its own sign-in. Call access depends on WebRTC and media permissions on the phone. For WebView startup failure the window offers the browser.

## Read-only mount

The Mac build reports whether it enabled the FUSE backend. To require it, run the usual build with `MEGAFISH_ENABLE_FUSE=yes`. To compile without it, set `MEGAFISH_ENABLE_FUSE=no`. The builder uses configured Sailfish repositories for the FUSE development libraries.

On the phone, use a terminal as the normal device user and run:

```bash
mkdir -m 700 "$HOME/Documents/MEGA Drive"
/usr/libexec/harbour-megafish/megafish-live-worker --mount-drive "$HOME/Documents/MEGA Drive"
```

Sign in at the prompts. Open **Documents → MEGA Drive** in a file manager. The terminal must stay open while you use the mount. Press Ctrl-C to unmount and sign out. Leave the mount folder empty before starting.

## Device checks

1. Queue a sample upload large enough to last several minutes. Enable queued upload resume, let it transfer part of the file, then close MegaFish. Reopen it and run the queue. After the local copy phase, check that the transfer begins near its previous byte count. Verify the uploaded SHA-256. Repeat after changing the local source and confirm that MegaFish refuses the changed queue item.
2. Create an upload request on the MEGA website, refresh the list on the phone and stop the request. Open the public upload link in a separate browser to confirm it has closed.
3. Test the FUSE mount with a small file and a folder. Read the file from another application, confirm that writes are refused, then disconnect and verify the mount is gone.
4. Open an existing direct chat and a meeting. Archive and unarchive a disposable room. Sign in to the separate chat window, send a sample message, and test microphone and camera permissions in a call.

Use **Places → Settings → Copy diagnostic report** for GUI diagnostics. Inspect unattended sync with `journalctl --user -b -u harbour-megafish-sync.service --no-pager -n 80` on the phone. For a FUSE failure, capture the mount command's terminal output.
