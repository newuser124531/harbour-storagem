# User guide

## Getting started

1. Open Newuser Storage M and sign in to your MEGA account. Tick **Remember sign-in** if you want to save this session. Complete two-factor authentication if required, then respond to any Sailfish secure storage prompt.
2. Tap **Drive** and open a folder. Tap a file to preview it, or open its action menu to download it, move it, or make it available offline.
3. Open **Offline** to view saved files and transfers. You can also configure folder sync and camera backup there.

## Screenshots

<p>
  <img src="screenshots/01-drive.png" width="220" alt="Browsing Coastal Field Notes in Drive">
  <img src="screenshots/02-pdf-preview.png" width="220" alt="Reading Project overview.pdf">
  <img src="screenshots/03-offline.png" width="220" alt="Viewing the saved Fieldwork folder offline">
</p>

## Using the app

- **Drive** opens cloud files. Use the shortcuts for favourites, recent files, shared items, and the Rubbish Bin. Pull down to refresh, sort, or select items. The three dots open actions for a single item, including **Select item** where selection is available.
- **Move to Rubbish Bin** submits a single-item move immediately. You can restore the item from the bin. To move an open folder, pull down and use **Folder actions → Move to Rubbish Bin**.
- In **Photos** and **Videos**, press and hold and then tap other items to select them. Use **Actions** to add them to an album or move them to Rubbish. Inside an album, press and hold for item actions, or choose **Select items** to manage several. **Remove from album** keeps the file in Drive. **Move to Rubbish Bin** moves the actual Drive file.
- In multi-select, use **All**, **Clear**, or **Actions** at the bottom of the view. Tap the cross to exit selection. Going back from the album chooser or a confirmation keeps the current selection. After a partial batch result, the unprocessed items stay selected.
- **Offline** lists saved folders and files directly below the **Transfers**, **Sync and backup**, and **Offline storage** rows. Pull down to search or filter by file type. Find saved downloads in **Transfers → History**.
- Tap a **PDF, Office document, spreadsheet, or photo** in Drive or Offline to preview it in the app. Newuser Storage M uses the installed Sailfish components for PDFs and photos when available. The Office preview shows extracted text or spreadsheet cell values. From the top of the preview, pull down and select **Open with…** to see the original layout, figures, and charts in a compatible app.
- In a photo preview, tap the pencil at the bottom right to crop, rotate, or adjust the original image using Sailfish Gallery. In a PDF, use Sailfish Documents’ highlight and note tools, then tap the upload icon at the top of the preview. The upload choices appear after the native editor finishes writing the working copy.
- Choose **Upload version** for a file you own whose cloud revision is still current, with MEGA versioning enabled. To keep a separate cloud file, choose a name and Drive folder under **Save a copy**. Both options need an active MEGA session. For photo editing, the installed encoder must support the format. Use a single-image JPEG, PNG, BMP, TIFF, or WebP up to 48 MiB and 50 megapixels.
- Choose **Open with…** from a file’s actions to open Sailfish’s chooser when several handlers are available. For large files, Newuser Storage M saves a copy to Downloads first. **Download…** saves a cloud file to a device folder, and **Save a copy** exports an offline file to Downloads for later use.
- Pinch to zoom in photo and document previews. Markdown previews display headings, lists, emphasis, and code. External images and links appear as text. Source files keep their indentation and scroll sideways for long lines. Video playback depends on device codecs.
- **Photos** in Drive collects cloud images. Newuser Storage M can preview supported camera RAW, and HEIC, HEIF, and HIF files use the device’s image readers.
- From the Sailfish app cover, tap the plus to open Upload at Cloud drive or the magnifier to search your drive.
- **Upload** lets you select files and folders together. Tap a folder to browse it, or use its selection icon to upload the entire tree. The Transfers queue accepts individual files and holds up to 256 jobs.
- **Settings → Storage** sets the default download destination, the parent folder for new sync pairs, and transfer preferences. Individual uploads and saved downloads support up to 8 GiB per file. Keep the app open during manual transfers. Choose an exact local folder when setting up a pair. The picker shows shared folders permitted by Sailjail and mounted cards. Use a card filesystem that supports Unix file ownership and permissions, such as ext4, for sync and resumable downloads.
- **Offline storage** can move the encrypted vault into a folder on the phone or memory card, while keeping 20 GB free. The move copies the local ciphertext without contacting MEGA.
- **Sync** can change both the phone and the cloud. Review the linked folders, direction, and conflict settings before enabling it. Keep an independent backup of important files.
- Open **Settings → MEGA Account and Security** to switch saved accounts, manage remembered sign-in, or set an app passcode. **Remember sign-in** stores the session and offline key through Sailfish Secrets. Signing out of MEGA keeps the offline key. **Remember sign-in → Remove saved sign-in** removes that profile’s saved credential and offline key, which can leave existing encrypted offline copies inaccessible.
- On the reconnect screen, **Clean up saved profile** requires the app passcode in the Harbour edition, or the Sailfish security code in the full build. **Delete encrypted offline copies** is unticked by default. A profile removal deletes the offline key even when the encrypted files are left on disk. Reconnect any card used by the profile before ticking the deletion option. If Sailfish Secrets denies permission to remove the credential, use **Start a fresh sign-in** to leave the old profile in place and use your MEGA account in a new local profile.
- **Automatic sync** follows the schedule for each folder pair. Offline copies refresh every 15 minutes. **Sync while locked or closed** uses the account’s saved session while the phone is awake and Sailfish can unlock secure storage without prompting.
- **Public links** let others access the linked files. Sharing or exporting local copies can make them available to other apps via Sailfish permissions.
- **Settings → About** shows the installed build and can copy a report for troubleshooting. The [feature tracker](FEATURE-TRACKER.md) records compatibility and known limits.
