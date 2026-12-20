# MegaFish 0.9.1

Private development preview for disposable MEGA accounts and sample files.

## Navigation and transfers

Open a folder, search, Favourites, Recent files or the Rubbish Bin as a Sailfish page. Swipe the page right from inside the display to go back. The root workspace retains the Home, Drive, Media and Menu tabs. Drive keeps search, creation, sorting and layout controls together. Menu shows the account’s plan, storage and transfer quota in one place.

Tap a successful download in Transfers to open the saved file. Tap a successful upload to open its local original. Both require a readable local file and an installed viewer. Transfer activity is kept for the current session.

## Remembered sign-in

After choosing **Remember sign-in** once, MegaFish tries to resume automatically when the phone is unlocked. **Unlock saved session** is available when Sailfish Secrets requires interaction. Existing 0.9.0 credentials remain readable with their original unlock policy. To use the new policy and enable offline storage, remove the old saved sign-in, sign in again and choose **Remember sign-in** once. Removing the local credential does not revoke the old remote session. You can revoke it from the official MEGA client.

The new owner-only Secrets collection can stay unlocked after the first successful device authentication. Screen-off and touch lock still end the cloud worker and clear the in-memory vault key. The app will request access again once the phone is unlocked. No account password is stored.

## Offline files and sync

In Drive, use a file or folder’s actions to choose **Make available offline**. A folder includes files inside its subfolders. Find the copy in **Menu → Offline files**. Tap **Sync now** to refresh it from MEGA, or opt in to automatic refresh while **Offline files** is open. Updates are download-only and replace the previous encrypted snapshot after the full refresh succeeds. A failed or interrupted refresh preserves the previous snapshot.

Copies use a private encrypted catalogue and authenticated encrypted file contents. A copy can be browsed after restarting MegaFish without a network connection once its saved sign-in has been unlocked. Tap a file to explicitly export a decrypted copy to Downloads and open it. Existing Downloads files are kept. Removing the saved sign-in makes its encrypted copies inaccessible. Remove unwanted copies through **Offline files** before removing the sign-in.

The preview supports 32 selections and up to 512 MiB of saved file content. A selection can contain up to 128 files and 128 folders, with a 64 MiB limit per file. A refresh may temporarily require space for both the previous and the new encrypted snapshot.

## Device checks

1. Open Drive and enter two nested folders. Swipe right within each page. Repeat from search and from a folder opened in search results. Verify system edge gestures and the display cutout.
2. Sign in, switch to another app and return. Choose Remember sign-in, then switch apps again, lock and unlock the phone, and relaunch. Check when the system asks to verify your identity. Recheck with an existing 0.9.0 saved credential.
3. Complete a download and an upload. Tap both successful rows. Remove one local original and verify the missing-file message.
4. Save a folder with a subfolder and two files. Go offline, restart, unlock, open Offline files and export a copy. Verify the exported bytes. Reconnect, update the cloud folder and sync again. Interrupt a subsequent refresh and check that the previous copy is still available.
5. Use Settings → Copy diagnostic report for any failed check. The report excludes names, paths and credentials.

Two-way sync, camera backup, background sync, Sailfish Share → Upload, media thumbnails, and larger or persistent queued transfers remain outside this preview.
