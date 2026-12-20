# MegaFish 0.17.0

Private preview for disposable MEGA accounts.

- **Saved accounts.** Open **MEGA accounts** in Settings or from sign-in. Choose **Sign in to another account**, sign in and use **Remember sign-in**. You can label and switch between saved accounts. Switching clears open previews and swaps the offline vault, transfer queue and sync settings. Existing saved sign-in and offline files from earlier versions migrate to the first profile.
- **File Requests.** Open an owned Drive folder and choose **File Requests** in its folder actions. Pull down for **Create request in this folder**. Enter the request title, details and display name. Share the generated link to accept uploads. Go to **Places → File Requests** to check, copy or stop requests created in MegaFish. Use **Open all requests on MEGA** for existing requests created elsewhere or editing settings. If a link is stopped on the website, checking it in MegaFish removes the stale local entry.
- **Active sessions.** Open **Cloud account → Active MEGA sessions** to see current and other live sessions. Use the context menu on an entry to sign it out.
- **Unattended sync.** In Settings, enable **Automatic sync** and **Sync while locked or closed** for the selected remembered account. The same saved sync pairs and camera rules run on their configured intervals. A Sailfish user timer checks for due work about every two minutes. It can run with the app closed or screen locked when the device is awake and Sailfish Secrets can supply the saved credential without a prompt. After reboot, unlock the phone and reopen the remembered account once before testing. The service yields to the foreground session when you reopen the app.
- Folder sync, folder transfers and the offline vault retain their existing file-size limits. Queued transfers remain separate from scheduled folder sync. MEGA chat and calls are outside this build.

## Device checks

1. Upgrade with `devel-su rpm -Uvh`. Reopen the saved account, open a previously saved offline file and run an existing two-way pair.
2. Remember a second account. Give both accounts different labels and save a sample file in each vault. Switch between them and verify that the Drive, offline files and sync pairs follow the selected account. Restart the app and confirm that the last selected account is retained.
3. Create a File Request on an empty folder. Paste its link into a browser signed out of MEGA and submit a sample file. Verify that it arrives in the target folder. Stop the request in MegaFish and check the link again. For a second request, disable it from the website and verify that the app clears the stale entry when checked.
4. Sign in to the test account in a separate browser. Open **Active MEGA sessions** in MegaFish and sign out the browser session. Confirm that MegaFish stays connected and the browser has to sign in again.
5. Set a short interval on a test pair and enable unattended sync. Add a cloud file, close MegaFish and lock the phone. Leave it awake or connected to power while waiting for the pair interval plus the timer delay. Verify the file arrives in the selected phone folder. Then change a phone file and verify that MEGA receives it on a two-way pair.
6. Disable unattended sync and verify that the next run leaves the test pair alone. Re-enable it, reopen MegaFish during a run and confirm there is only one runner. Exercise Wi-Fi-only rules and charging-only camera backup.

Use `systemctl --user status harbour-megafish-sync.timer` and `journalctl --user -b -u harbour-megafish-sync.service --no-pager -n 80` on the phone. If the user journal is inaccessible over SSH, use `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80`. The graphical diagnostics are under **Places → Settings → Copy diagnostic report**.
