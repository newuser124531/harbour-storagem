# MegaFish 0.21.0

Private preview for disposable MEGA accounts. The standard AArch64 RPM has FUSE disabled. This version removes chat, calls and meeting links.

| Area | Workflows |
| --- | --- |
| Drive | Tap breadcrumbs to return to a folder. MegaFish remembers each folder's sort and list or grid layout. Choose an upload destination in the upload dialog. Copy and move offer Stop, Skip and Keep both for name collisions. Versions and folder members have Previous and Next pages. |
| Transfers and offline | Select files on a mounted microSD card under Removable storage. Queued downloads interrupted while the phone is offline can retry when connectivity returns. A Wi-Fi-only queue waits for Wi-Fi. Open an offline file's actions to publish an edited copy from Downloads as a new cloud version. Versioning must be enabled and the original revision must still be current. Refresh the offline copy to work from the new version. |
| Media | Swipe between adjacent photos in a loaded grid or offline folder. GIFs animate within the preview limit. HEIC, RAW and other supported formats use installed Qt image codecs. The built-in Office reader shows text and stored cell values. PDF viewing uses the Sailfish Documents component. |
| Sharing | Incoming shares show owner and access where MEGA supplies them. Full access permits moving an item into a displayed child folder or permanently deleting it after confirmation. Create and revoke album links. Verify a contact by comparing their fingerprint through a separate trusted channel. MegaFish checks for new share and contact invitations while an authenticated foreground session is idle. |
| Account | Change a password or set up and disable two-factor authentication in Account security. Device Centre lists up to 64 registered backups and provides pause and resume where the remote client supports them. Account creation, recovery and billing open the corresponding MEGA browser pages. |
| Sync | Configure up to 16 pairs. A scan can process up to 768 entries across 128 folders and 24 levels. Transfer and SDK operation limits also apply. Conflict review shows both sizes and modification times. The encrypted history records transfer, conflict and skip outcomes, up to 96 paths per run. |
| App | Settings offers an optional separate passcode. The app closes its foreground session and previews when it locks. The phone's language setting selects a partial European Portuguese catalogue with English fallback. |

## Scope still open

- Drive still bounds each scroll and selection window to 288 items. Copy and move have no explicit replace or folder merge. Incoming-share moves are limited to direct child folders.
- Retry and verified byte progress apply to eligible transfer paths. Coverage across all transfer types and simultaneous operations remains incomplete.
- Broader system file-provider integration, a forced Open with chooser, and guaranteed HEIC or camera RAW decoding on an unmodified phone remain open. Local sync mirrors are accessible as ordinary device folders.
- Conflict review has no side-by-side content preview. Sync and camera logs remain bounded. Remote sync changes and closed-app runs are checked on a schedule. Immediate push while closed is unavailable. The phone must be awake and Sailfish Secrets must be able to supply the saved credential. After reboot, unlock the phone and reopen the saved account once before testing unattended runs.
- Registration, account recovery and billing use MEGA's browser workflows. Portuguese translation covers common screens and actions. Device and primary-account qualification are still pending.

## Jolla acceptance checks

1. Reopen two disposable saved accounts and switch between them. Open an existing offline file and confirm the correct account, queue and sync pairs appear. Check that the upgraded launcher offers one MegaFish app.
2. Create nested folders, set different sort and layout options, and return using breadcrumbs. Open Upload and change the destination. Repeat with a microSD file. Copy onto a matching name with Skip and Keep both and confirm the original file remains intact.
3. Export an offline file, edit the copy in Downloads and publish it. Confirm the new current version and the older version in MEGA. Change the cloud file from another client and confirm that write-back from the stale offline copy is refused.
4. Test photo swiping and GIF playback, a TXT file, a sample Office document and a PDF with Sailfish Documents installed. Check that private previews close when the device locks.
5. From a second test account, share a folder and send an invitation. Verify the owner and access rows, then test move and deletion on disposable files. Check the album link and a File Request link from a signed-out browser. Verify a contact fingerprint and exercise Device Centre with a test backup registered by another MEGA client.
6. Enable the app passcode, leave and reopen MegaFish, and try an incorrect passcode before entering the correct one. Change and remove it. Enable and disable MEGA two-factor authentication with a test authenticator and verify sign-in after a password change.
7. Interrupt a queued download and reconnect. Verify that only the intended file resumes. Close MegaFish and lock the phone with an opted-in sync pair due. Confirm that the pair runs while the phone is awake, then repeat after reboot and first unlock.

Use **Places → Settings → Copy diagnostic report**. For background sync, query `journalctl --user -b -u harbour-megafish-sync.service --no-pager -n 80`. If the SSH session cannot read the user journal, use `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80`.
