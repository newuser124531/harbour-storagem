# MegaFish 0.11.1

This private preview fixes remembered sign-in and access to encrypted offline storage.

## Restore a saved sign-in

Open MegaFish with the screen unlocked. If automatic restoration needs device authentication, select **Unlock saved sign-in** and complete the device prompt. MegaFish reports progress through secure storage and the MEGA connection. A storage read that times out can be retried. Saved sign-ins and vault keys created by earlier versions are reused.

If MEGA reports that the saved session has expired, choose **Sign in with password** and use the same MEGA account. Open **Settings → Remember sign-in**. If needed, select **Unlock offline storage**, then select **Update saved sign-in**. The updated MEGA credential uses the existing offline key, so your offline copies, sync rules and transfer queue remain accessible.

A network failure during resume stops the local connection while preserving the saved MEGA session. Access to the offline vault is independent of that network connection.

## Device checks

1. Upgrade over 0.11.0 with a saved sign-in. Reopen MegaFish and verify access to **Offline files**, **Syncs** and pending **Transfers**.
2. Lock and unlock the phone, then repeat with device authentication. Try again in airplane mode and open a file from **Offline files**.
3. If the app reports an expired session, use the password recovery above, relaunch and check that the existing offline copy still opens.

If a check fails, use **Settings → Copy diagnostic report**. The `MEGAFISH_SECRETS_READ`, `MEGAFISH_VAULT_OPEN` and `MEGAFISH_SAVED_SESSION` markers show which stage failed.

See [0.11.0](RELEASE-0.11.0.md) for the previous release's transfer, sharing and sync changes.
