# MegaFish 0.32.0

Private preview for disposable MEGA accounts. The standard AArch64 build keeps FUSE disabled.

- **Offline → Offline storage** shows free space on the phone and on each mounted, writable SD card. Choose a drive and use the capacity slider. MegaFish leaves 20 GB free on the chosen drive, plus space for encrypted writes in progress.
- **Move** copies the encrypted catalogue, saved files and upload checkpoints directly between drives. MegaFish verifies the ciphertext before switching. The vault key stays in Sailfish Secrets. If the active card is absent, reinsert it and unlock offline storage. If the screen locks during a move, unlock and retry.
- Python and other supported source previews wrap long lines and keep syntax colours. Video previews use Sailfish GStreamer with Qt Multimedia as a fallback. Available codecs depend on the device.
- Closing a preview stops playback, releases private decrypted staging and clears the viewer. Files explicitly exported to Downloads, shared with another app or mirrored to an ordinary folder have a separate lifetime.

## Jolla acceptance checks

1. Build and install on the Jolla Phone 2026. Open a disposable account with an existing offline folder and saved file.
2. With the phone offline, go to **Offline → Offline storage**, select an SD card with enough free space, and tap **Move**. Open the existing folder and file after the move. Restart MegaFish and repeat. Move back to the phone with the network still off.
3. Close MegaFish and remove the active SD card. Reopen MegaFish and check the reinsertion message. Reinsert the card and unlock. On disposable data, separately interrupt a large move by locking the screen and confirm the source still opens.
4. Open a Python file with a line wider than the screen, tabs and blank lines. Check wrapping and scroll to the last line.
5. Play a regular H.264/AAC MP4 from Drive and from Offline. Seek and pause, then swipe back and confirm audio stops immediately. Repeat with a larger streamed MP4. While viewing a cloud photo, request the next photo and swipe back before it opens.
6. Review the [feature tracker](MegaFish-feature-tracker.md) and complete the remaining [feature acceptance checks](RELEASE-0.26.0.md#jolla-acceptance-checks).

Use **Copy diagnostic report** in the Settings pulley or run `devel-su journalctl -b _EXE=/usr/bin/harbour-megafish --no-pager -n 80`.
