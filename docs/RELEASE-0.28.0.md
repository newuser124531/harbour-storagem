# MegaFish 0.28.0

Private preview for disposable MEGA accounts. The standard AArch64 build keeps FUSE disabled.

| Area | Changes |
| --- | --- |
| Quick Tabs | Drive and Offline have permanent shortcuts on the main browsing pages. Settings can add Photos between them. Opening a tab restores its browsing path and an available scroll position. Native page pushes, pull-down menus and swipe-back handle navigation. |
| Drive | Search and Upload sit above Favourites, Recent files, Shared, Rubbish Bin and Settings. Photos is available here when its tab is disabled. File Requests opens from Shared and Contacts and notifications is in its pulley menu. |
| Offline | Transfers with queue status and Sync and backup appear before saved files. Offline storage stays available below the file list and in the pulley menu. |
| Multi-select | Enter from the select icon, the pulley or an item's menu in Drive and Rubbish Bin. Select all when the complete list fits, or add up to 24 items from the available rows while retaining earlier selections. Clear selection leaves selection mode active. Actions depend on the current view and eligible items. |
| Theme | Use Sailfish theme icons and Ambience colours for the bottom bar, shortcuts, selection and the file views. Shared controls wrap long labels and preserve touch targets. |

The [feature tracker](MegaFish-feature-tracker.md) records both platform limits and keeps primary-account qualification open.

## Jolla acceptance checks

1. Open **Drive → Travel → a nested folder**, then switch to Offline and back. Verify the folder and visible scroll position, and swipe back up one level. Verify the breadcrumb and then tap the active Drive tab to return to its root.
2. In **Drive → Settings**, turn on **Show Photos tab**. Open Photos, switch between Photos and Videos, and open Albums from the pulley. Return to Drive, turn the Photos tab off and open the Photos shortcut there. Reopen the app to verify the preference persists.
3. Verify the pull-down menu in a writable Drive folder, Shared, Rubbish Bin, Photos and a folder picker. Check that each offers only applicable actions. Long-press a file and choose **Select items**, then compare list and grid selection.
4. In selection mode, tap **Select all**, **Clear selection** and **Actions**. In a large folder, select files in two loaded windows and verify the total stays within 24. Select folders and files together to review queue and offline eligibility. Exercise add and remove favourites, copy and move, and Rubbish Bin restore in the test account.
5. From **Offline**, open Transfers and return by swiping back. Open Sync and backup, set up a folder pair and check camera backup. Queue a download or upload from Drive and confirm Transfers opens under Offline. Verify account switching clears remembered tab paths.
6. Check portrait and landscape, the Jolla cutout, light and dark Ambiences, larger text, a right-to-left language, and long filenames across list and grid. Complete the [feature acceptance checks](RELEASE-0.26.0.md#jolla-acceptance-checks) before everyday use.

For diagnostics, use **Drive → Settings → Copy diagnostic report** or run `devel-su journalctl -b _EXE=/usr/bin/harbour-megafish --no-pager -n 80` on the phone.
