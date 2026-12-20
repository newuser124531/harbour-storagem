# MegaFish 0.30.0

Private preview for disposable MEGA accounts. The standard AArch64 build keeps FUSE disabled.

- MegaFish follows the active Sailfish Ambience. An existing Fjord setting now follows Sailfish, and Plain remains available.
- Open **Drive → Settings → Appearance** for the live preview, background, list density, text size, icon size, icon style and the default Drive layout.
- Press and hold a selectable item to select or deselect it in Drive list and grid views and in the Rubbish Bin. The three-dot menu opens file actions. The selection bar and pulley retain Select all, Clear selection and Actions.
- Drive shortcuts remain individually tappable. Offline uses compact rows for Transfers and Sync and backup.

## Checks on the Jolla

1. Switch Sailfish Ambiences while MegaFish is running. Verify the background and icons follow the system. Select Plain and then return to Sailfish Ambience from the Appearance page.
2. Change text and icon sizes independently. Check the live preview, Drive rows, grid tiles and bottom tabs. Try the outline icon style then switch back to Sailfish icons. Reset size and spacing and verify the three sizing controls return to Standard.
3. In Drive, press and hold a file, then press and hold another. Press and hold either again to deselect it, and tap an item while selecting to toggle it. Repeat in grid view and Rubbish Bin. Tap the three-dot button to check Details and More actions. Verify a press and hold neither opens the file nor toggles it again when released.
4. Read the [feature tracker](MegaFish-feature-tracker.md) and complete the [feature acceptance checks](RELEASE-0.26.0.md#jolla-acceptance-checks) before everyday use.

For diagnostics, use **Copy diagnostic report** in the Settings pulley or run `devel-su journalctl -b _EXE=/usr/bin/harbour-megafish --no-pager -n 80` on the phone.
