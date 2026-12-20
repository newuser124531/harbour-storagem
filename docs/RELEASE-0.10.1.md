# MegaFish 0.10.1

Private development prerelease for disposable MEGA accounts.

Sailfish Share can launch MegaFish when it is closed. The app receives file shares and selected plain text. Open the destination folder in Drive, then confirm **Upload shared files here**. Plain text uses private RAM until you confirm the upload. It is cleared when the app closes or the device locks.

## Device check

Close MegaFish. Share a small .txt file from Documents or File Browser and select **Upload to MegaFish**. Select a Drive folder, confirm and verify the file contents in MEGA. Repeat with MegaFish on the cover screen and with selected plain text, if the sending app offers it.

Use **Settings → Copy diagnostic report** for an upload error. For a handoff failure, check the Jolla's journal for the `MEGAFISH_SHARE_` messages. They omit shared names and contents.

See [MegaFish 0.10.0](RELEASE-0.10.0.md) for the other features and device checks.
