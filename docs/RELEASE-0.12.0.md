# MegaFish 0.12.0

Cloud drive opens first. Search and Upload are visible from the folder, and the bottom bar opens Drive, Offline, Transfers and Places. Places contains favourites, incoming shares, recent files, media and Rubbish Bin.

The interface follows Sailfish Ambience on a fresh installation. Appearance offers a plain background, list density, larger file text and a grid view. The app retains existing Appearance selections. Folder and file actions use Silica menus, and moving an item to Rubbish Bin gives you time to cancel before it is moved.

Offline files show a separate encrypted copy. Supported images and short UTF-8 files open in a private preview. Use **Save a copy to Downloads** to obtain a readable file, or **Open in Sailfish** to save it and hand it to an installed viewer. The Transfers page has a queue and a session history. Sync and backup uses the existing folder sync and camera backup engine. Start camera backup from Transfers and choose its cloud destination. Background schedules follow the existing settings in **Settings**.

The **Reconnect** page offers a retry, password sign-in and access to offline files when their storage is unlocked. **Use password instead** lets a saved-session unlock be interrupted without deleting the saved record.

## Device check

1. Install over the previous private candidate. Open with a disposable MEGA account. Confirm Drive loads first and the right-aligned titles, pulley and bottom bar clear the Jolla Phone's cutout in both orientations.
2. Open a folder, try Search and list/grid, and tap and long-press a file's actions. Open Details, create or rename a test file, and cancel a move to Rubbish Bin during the countdown.
3. Change the system Ambience, then try Plain and larger file text in **Places → Settings → Appearance**.
4. Pin a file and open it through Offline. Reopen Drive from Offline to check back navigation. Exercise a transfer from Sailfish Share and choose its destination.
5. Set up a folder sync and a camera backup to spare test folders. Check the queue, history and sync conflict controls with disposable files.
6. Reopen with a saved sign-in, try reconnecting with the network off, and switch to password entry during a retry. Use a password manager to check that ordinary app switching leaves the sign-in fields in place.
7. Use **Places → Settings → Copy diagnostic report** if an operation fails. Check installed QML with `harbour-megafish --check-qml`.

Private preview for disposable MEGA accounts. Existing file-size, transfer, foreground and sync limits apply.
