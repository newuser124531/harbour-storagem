# MegaFish 0.24.0

Private preview for disposable MEGA accounts. The standard native AArch64 build disables FUSE.

| Area | Changes |
| --- | --- |
| Transfer progress | **Keep download progress** covers eligible saved downloads and regular sync downloads. **Keep upload progress** adds encrypted checkpoints for direct uploads, regular sync uploads and camera backup. Uploads require an unchanged source and a session MEGA still accepts. |
| Reconnect | Reopening an account can resume a saved download from a nested Drive folder. An uncertain queued upload is compared against the cloud destination. A confirmed match completes the job. For an inconclusive result, inspect the destination and use **Allow upload retry** before running the queue again. |
| Files | Open Drive, then go to **Sync and backup → Browse Drive from Files** to set up a download-only mirror at the Drive root or open an existing pair. The mirrored files can be opened from their device path in Files and compatible pickers. A compatible optional read-only FUSE mount can provide live access. |
| Unattended sync | The opted-in background service watches local files and MEGA changes during bounded sessions while the phone is awake. The user timer starts new sessions and catches up after wake. Sync requires the selected account’s saved credential to be available without a prompt. |
| Language | All 47 DeejayFish language choices are available, with 1,668 Qt messages in each catalogue. |

The [feature tracker](MegaFish-feature-tracker.md) records remaining coverage and platform limits. Native build and live Jolla checks are pending. Chat and calls remain excluded.

## Jolla acceptance checks

1. Upgrade with an existing disposable account vault, queue and sync pair. Enable **Keep download progress** and **Keep upload progress**. Interrupt a large saved download in a nested Drive folder, close and reopen MegaFish, then reconnect. Confirm the download continues and compare its checksum with the source. Repeat for a regular sync download and an upload from a sync pair. Check that the chosen upload source remains unchanged.
2. Interrupt a queued upload near completion. Reconnect and verify that an existing byte-identical cloud file completes the queue job without a duplicate. Repeat with an unrelated same-size file and with the destination file absent. In both cases the job should remain queued until you inspect the destination and choose **Allow upload retry**. Cancel a waiting download and confirm it stays stopped.
3. Open Drive, create a mirror from **Sync and backup → Browse Drive from Files**, then open a mirrored file in Files and in an app with a document picker. Check that a cloud update reaches the mirror and a local edit stays local. Verify normal folder scan limits and the behavior of an existing pair.
4. Enable **Automatic sync** and **Sync while locked or closed**. Close MegaFish. After the user timer has started a watcher, change a nested local file while the phone is awake and watch for the new version in MEGA. Change a cloud file from another client and check the mirror. Repeat with the screen locked while the phone stays awake, then let it suspend and verify catch-up after wake.
5. Reopen MegaFish while a background sync is active and verify the foreground session takes over without a second writer. Switch accounts and check that the previous account’s saved download, queue and mirrors remain isolated. Reboot and confirm unattended sync can start after first unlock.
6. Select a language under **Settings → Language**, reopen the app and check the new labels in Settings, the queued-transfer page and Sync and backup. Confirm that there is no FUSE dependency in the standard RPM.

On the phone, use `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80` for service diagnostics. The app report is under **Places → Settings → Copy diagnostic report**.
