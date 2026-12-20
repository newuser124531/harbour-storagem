# MegaFish 0.22.0

Private preview for disposable MEGA accounts. The standard AArch64 build disables FUSE. Cloud media streaming remains optional. Chat, calls and meeting links remain excluded.

| Area | Changes |
| --- | --- |
| Drive | Scroll forward or backward through folder pages. The app keeps up to 288 rows in memory at a time and preserves up to 24 selected items across that window. Copy and move add a custom name, a replace option that saves the displaced file under a numbered name, and folder merge that preserves both matching files. Custom names, replacement and merge are offered for one clipboard item at a time. Move merge leaves emptied source folders in place. |
| Accounts | Sign-in offers in-app account creation and confirmation using the link MEGA emails you. Recovery sends an email and can set a new password after verifying your recovery key. MEGA's website covers other recovery options. Plans and billing displays SDK prices and hands checkout and subscription management to MEGA. |
| Sync | Compare local and cloud text, supported images, or Office text in private RAM for files up to 8 MiB. Encrypted history includes more paths, totals and prefilter reasons for camera backup. SDK node updates prompt a check of eligible pairs while the app has an authenticated session. |
| Transfers | Enable Keep download progress for nonempty downloads of any supported size. Checkpoints resume at verified block boundaries. Queues retry eligible definitive failures when the connection returns. Unconfirmed cloud writes still require review. |
| Sharing | Users with full access can choose a destination within the same incoming share. Device Centre pages through registered backups and offers supported pause and resume actions. Opted-in unattended sync also checks for new shares and contact invitations while the phone is awake. |
| Language | Added European Portuguese translations for the new and updated screens. Remaining strings use English. |

The [feature tracker](MegaFish-feature-tracker.md) records full coverage and scope. General file providers and arbitrary external pickers remain platform-dependent. True push while suspended, automatic closed-app sync across all reboot and credential states, universal transfer resumption, native billing for every purchase channel and full translation coverage remain open.

## Jolla acceptance checks

1. Browse a disposable Drive folder with more than 300 entries. Select items near the beginning, scroll through the cache limit, select another item and use a batch action. Scroll backwards and check that the original selection returns. Test a custom paste name, replace with a preserved copy and merge with two colliding files.
2. Create a disposable account and paste its emailed confirmation link. Request a recovery email, verify that an incorrect key fails, then test recovery with that account's valid key. Verify that the app can sign in with the changed password. Compare the prices shown on the new page with MEGA's checkout.
3. Create a conflict using two different TXT files under the same name and run a sync. Compare the contents and choose Keep both. Test photo or Office comparison, and lock the phone during a comparison to check that the previews clear. Check history after a camera run with mixed media and exclusions.
4. Start a queued download with checkpoints enabled. Drop the connection after some progress, reconnect and verify the resulting file against the source. Repeat with the alternate save flow. Verify that a failed upload does not overwrite an existing cloud file.
5. On a disposable incoming share, move a file from a nested directory to a sibling with full access. Verify rejection when permissions are removed. Use a second client to register a backup, then check its Device Centre record and control support.
6. With the selected account opted in to unattended sync, send an invitation from another account and verify a generic phone notification while the app is closed and the phone is awake. Test sync after reboot and first unlock. Earlier device acceptance steps for the saved-account and offline workflows still apply.

For unattended-sync diagnostics, run `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80` on the phone. The app's diagnostic report is under **Places → Settings → Copy diagnostic report**.
