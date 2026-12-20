# MegaFish 0.29.0

Private preview for disposable MEGA accounts. The standard AArch64 build keeps FUSE disabled.

- Fjord uses the background, palette, icons and relative dimensions of the approved Quick Tabs prototype. Switch to Sailfish Ambience or Plain in **Drive → Settings → Appearance**.
- The Drive home shows all six shortcuts in two columns. With Photos in the bottom bar, the other four collection shortcuts stay visible and Settings spans both columns.
- Offline opens with Transfers and Sync and backup. Saved items come next, followed by Offline storage. Use the pulley to search or manage storage.
- Section titles wrap within the content margin. Multi-select shows a checkmark and a highlighted row for each selected item, and keeps Select all, Clear selection and Actions visible.

## Jolla acceptance checks

1. Set **Appearance → Background → Fjord**. Compare Drive, Offline and Settings with the Quick Tabs prototype. Check both safe insets, portrait and landscape, font enlargement, long filenames and a right-to-left language.
2. Turn **Show Photos tab** on and off from Settings. Verify Drive always offers Favourites, Recent files, Shared, Rubbish Bin and Settings. With Photos as a tab, Settings spans two columns. Switch tabs from a nested folder and swipe back.
3. Check the pulley in Drive, Photos, Offline and a folder picker. Long-press a Drive item, choose **Select items**, use Select all and Clear selection, and compare the Actions list with the selection. Test Rubbish Bin restore on a disposable file.
4. In Offline, open Transfers and Sync and backup, then return to browse a saved copy. Try **Search offline files** and **Clear search** from the pulley. Check the storage limit and usage through **Offline storage** below the saved items.
5. Switch to **Sailfish Ambience** and confirm the active system palette returns. Complete the [feature acceptance checks](RELEASE-0.26.0.md#jolla-acceptance-checks) before everyday use.

For diagnostics, use the Settings pulley’s **Copy diagnostic report** or run `devel-su journalctl -b _EXE=/usr/bin/harbour-megafish --no-pager -n 80` on the phone. [Feature tracker](MegaFish-feature-tracker.md)
