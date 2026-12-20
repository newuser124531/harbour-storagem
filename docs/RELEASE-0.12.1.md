# MegaFish 0.12.1

Offline files are available from the sign-in screen and from Drive. Use **Unlock offline storage** on the Offline page to open the existing encrypted vault through Sailfish Secrets. This action reads the vault key without reconnecting to MEGA. A live session still has to match the vault's account before the app shows its copies.

Upgrade over the previous version to keep saved sign-in and encrypted copies. Reconnect to MEGA is a separate action. Status messages show whether secure storage is waiting for authentication, could not open the vault, or is waiting to verify the account.

## Device check

1. While online and using a remembered test account, save a test file for offline access.
2. Close MegaFish, enable airplane mode and reopen MegaFish. Open **Offline files**, select **Unlock offline storage**, and complete device authentication if prompted. Open the saved file.
3. Reconnect and confirm that the same file is available in **Offline** while signed into its MEGA account.
4. Lock and unlock the phone, then repeat. If it fails, pull down **Copy diagnostic report** on the Offline page. The `MEGAFISH_OFFLINE_UNLOCK_REQUEST`, `MEGAFISH_SECRETS_READ`, and `MEGAFISH_VAULT_OPEN` entries identify the stage reached.

Private preview for disposable MEGA accounts.
