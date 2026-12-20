# MegaFish 0.23.0

Private preview for disposable MEGA accounts. The standard native AArch64 build disables FUSE.

| Area | Changes |
| --- | --- |
| Transfers | With Keep download progress enabled, Save a copy retries a lost connection from verified blocks. An unlocked account vault saves reconnect intent for the selected download and eligible queues. Use Transfers to stop waiting. An unconfirmed cloud write requires checking its destination. |
| Drive and offline files | Save eligible selections as separate encrypted offline copies. Upload can open the Sailfish file picker. File actions offer MegaFish preview, a Sailfish handler and Share. Drive can open a paired folder’s local mirror. |
| Sync | The user timer catches up on missed checks after boot and wake. Sailfish must make the saved credential available without prompting. The encrypted journal keeps up to 12 recent runs per pair within its storage budget. Select a run to see the file outcomes. |
| Billing | View MEGA-reported plan expiry, subscriptions, renewal status, dates and payment providers. Checkout and subscription changes open at the billing provider. |
| Language | Select a language under Places → Settings → Language, then reopen MegaFish. This build includes all 47 DeejayFish language choices. Each shipped catalogue covers 1,664 extracted interface messages. |

The [feature tracker](MegaFish-feature-tracker.md) records remaining coverage and platform limits. The release still needs the native build and the checks below. Chat and calls remain excluded. Cloud streaming is optional.

## Jolla acceptance checks

1. Upgrade a disposable account with an existing vault and queue. Save a cloud file with **Keep download progress**, disconnect midway, reconnect and compare the saved file to the source. Repeat with a queued download and close MegaFish while it is waiting. Reopen it and confirm the queue resumes. Also verify that cancelling a wait prevents an automatic retry and that switching accounts cannot replay the previous account’s jobs.
2. Open **Upload → Choose a file in Sailfish** and choose a permitted device file and a microSD file. Verify the upload goes to the selected Drive folder. Use **Open with…** from both Drive and Offline files. Check that choosing a viewer works and that the Downloads copy is created only for external hand-off.
3. Select several items in Drive and make them available offline. Confirm that completed encrypted copies persist when a later file cannot be saved. Open a paired folder’s local mirror from its Drive actions.
4. Run a folder sync with changed, excluded, unchanged and conflicting files. Open the individual run and inspect the outcomes. Verify that history is still accessible after relaunch and that an older vault’s history remains readable.
5. Enable unattended sync for the saved account. Check a local change while the app is closed and the screen is locked, with the device awake. Reboot, unlock the device once and leave MegaFish closed. Check that the next due sync completes and that there is no authentication prompt. Test charging-only camera backup separately.
6. Open Plans and billing on an account reporting a subscription. Compare its renewal date, cycle and provider with the corresponding account portal. Verify the management link without changing a subscription.
7. Change the language, reopen MegaFish and check the Drive, Transfers, Offline files, sharing and sign-in pages. Return to **Follow Sailfish language** and reopen once more.

For unattended-sync diagnostics, run `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80` on the phone. The app report is under **Places → Settings → Copy diagnostic report**.
