# MegaFish 0.27.0

Private preview for disposable MEGA accounts. The standard AArch64 build keeps FUSE disabled.

| Area | Changes |
| --- | --- |
| Drive | Search, Upload and the list or grid switch sit together. Pull down for **New folder**, **Select items**, **Sort and view** and folder actions. File actions use native context menus. Grid columns adapt to available width. |
| Navigation | **Offline**, **Transfers** and **Places** open from Drive home. Nested pages use Sailfish swipe-back. Places groups storage and account access, favourites, recent files, media, albums, sharing, File Requests and device tools. |
| Transfers | **Queue** shows live progress and queue controls. **History** shows completed and failed jobs. The Drive progress panel opens the full transfer view. |
| Offline files | See vault usage, search saved files and swipe back through saved folders. Pull down within a saved copy for sync, export and removal where available. |
| Sign-in and settings | Saved sign-in, password, verification and offline access keep their own controls. The sign-in pulley menu holds account creation, recovery and settings. Transfer and sync preferences have dedicated pages. |
| Ambience and cover | File rows, shortcuts and selection use Sailfish theme colours. The cover shows generic activity and percentage while an unlocked session has an active transfer. |
| Languages | Each of the 47 DeejayFish language catalogues covers 1,682 Qt messages. |

The [feature tracker](MegaFish-feature-tracker.md) retains #23 for ambiguous MEGA upload outcomes and #46 for live access from arbitrary Sailfish file pickers. The ARM64 build and Jolla verification are pending.

## Jolla acceptance checks

1. In **Drive**, open a folder and subfolder. Return one level by swiping and jump to an ancestor from the breadcrumb row. Switch between list and grid from a scrolled position. Long-press a file in each view, then use the pull-down menu to select several items and open batch actions.
2. From Drive home, enter **Places**, **Transfers** and **Offline**. Confirm that swiping back returns to the previous page and preserves the Drive position and layout. Verify account storage, shared collections, File Requests and Settings from Places.
3. Run a download and an upload. Check the direction and progress on Drive and Transfers. Pause a supported file, reopen its queue entry and check History after it finishes. Minimize the app and check that the cover shows generic activity without account or file details.
4. With a remembered test account, unlock offline storage. Verify usage after saving a copy and changing its storage limit. Search a copy, browse nested folders, open a document and use the copy's pull-down actions. Check that swiping back walks up one level.
5. Test light and dark Sailfish ambiences, the larger file text setting, portrait and landscape, and a right-to-left language. Check long names, media thumbnails, the Jolla cutout and edge-swipe behaviour.
6. Check saved sign-in, password fallback, two-step verification, account switching and offline access from sign-in. Before using a primary account, complete the [previous feature acceptance checks](RELEASE-0.26.0.md#jolla-acceptance-checks).

For user-visible errors, use **Places → Settings → Copy diagnostic report**. For QML logs, run `devel-su journalctl -b _EXE=/usr/bin/harbour-megafish --no-pager -n 80` on the Jolla.
