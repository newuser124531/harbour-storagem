# Privacy

Newuser Storage M exchanges cloud data directly with MEGA through the official SDK. Newuser Storage M has no separate account server or application-added analytics. MEGA’s service and privacy terms apply to the remote account and transfers.

Passwords and two-factor codes pass through memory during sign-in. If you choose **Remember sign-in**, Sailfish Secrets stores the session credential and the key for that profile’s offline vault. Newuser Storage M stores settings, a recovery journal, and encrypted offline content on the phone. The vault can be placed on a microSD card. Keep access to your MEGA account and independent backups, particularly before removing a saved sign-in or changing storage.

Exports and local mirrors are ordinary files governed by Sailfish permissions. A public link can grant access to the recipient. The app uses the selected settings when transfers, backups, or unattended sync are enabled.

When saving a sign-in, the app can reuse the loaded file tree in private RAM for the same account and session. After a successful saved reconnect, the app can retain an authenticated, encrypted copy of the MEGA SDK file-tree database in its private data directory. The cache is limited to 512 MiB per saved profile, subject to available RAM and storage, and is tied to that saved session. Snapshots older than seven days are discarded on the next read. The app decrypts an encrypted snapshot only in private RAM, using the vault key obtained through Sailfish Secrets. It verifies the session with MEGA before opening the drive.

In-app previews and native edits use private RAM copies. The Harbour PDF reader renders one page at a time in memory, and Office previews stage only embedded raster figures. Document previews do not fetch remote images or run document macros. Newuser Storage M sends an edited file to MEGA only after you choose **Upload version** or **Save a copy**. Leaving the edit workflow or locking the phone releases its temporary files.

**Open with…** normally passes a temporary decrypted copy to a Sailfish handler from a hidden, owner-only folder. The receiving app can read it and may keep its own copy. Newuser Storage M clears its temporary copy on return, when the display locks or switches off, when the app closes normally, or after five minutes. A later launch can clear stale temporary copies. Files above the temporary preview limit open from an export in Downloads.

**Copy diagnostic report** puts build and device information, the secure-storage journal phase, and operation results on the clipboard. The optional SSH reconnect diagnostic collects elapsed times and cache results for one attempt. Both exclude credentials, account identifiers, file names, and raw system logs. Review diagnostic information before sharing it.
