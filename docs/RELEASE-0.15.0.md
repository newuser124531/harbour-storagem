# MegaFish 0.15.0

Private preview for disposable MEGA accounts.

Individual files up to 8 GiB can be saved from Drive to a phone directory. Large downloads temporarily store a readable copy in a hidden, owner-only directory on the selected filesystem. MegaFish publishes the file after the SDK completes the transfer and preserves any existing destination file. Cancelling or locking the device clears the staging directory during normal shutdown. If the app or phone crashes, check for a leftover `.megafish-save-*` directory in the selected destination after the transfer has ended. In-app previews, encrypted offline copies, uploads, sync and queued downloads retain the 256 MiB per-file limit.

Transfers offers **Pause file** and **Resume file** during an active upload or download. The worker and authenticated session must stay alive. The existing transfer deadline still applies while paused. After an interruption or restart, a retry starts the file again.

Open **Places → Albums** to create, rename, delete or open an album. Open a file's actions to add it. From inside the album, file actions can remove the album entry or set the cover. Removing an album or entry leaves the file in Drive.

Use **Import MEGA link** from a writable Drive folder. The preview opens a public file or lists a public folder and its subfolders before you confirm **Import entire link**. The preview runs independently from the account's folder listing. Partial imports at a selected subfolder and imports beyond the existing 48-item and 12-level limits remain unavailable.

Incoming shares offer **New folder** and **Upload to shared folder** with read-write or full access. A full-access share also offers **Rename** for items inside the share. The current upload picker accepts one local file at a time for an incoming share. The worker rechecks share ancestry and permission before changing anything.

Use **Places → Contacts and notifications** to invite or remove a contact, reply to an incoming invitation, withdraw a sent invitation or send a reminder. The notifications view shows account alerts and can mark them as read across MEGA clients.

The in-app PDF, text, Office and media viewers from 0.14.0 remain available. Native document rendering and media playback use the components and codecs installed on the phone.

## Device checks

1. Upgrade with `devel-su rpm -Uvh`. Reopen a remembered session, open an offline PDF and confirm an existing two-way sync works in both directions.
2. Save a sample file larger than 256 MiB and compare its SHA-256 with the source. Try an existing filename, cancel a transfer and lock the phone during a different transfer. Check that the existing file is preserved and incomplete files are absent from the chosen destination.
3. Start an upload and a download. In **Transfers**, pause and resume each file. Verify that bytes stop increasing while paused and the completed file matches its source.
4. Create an album, add a photo and a video and open both. Set the cover and check it in another MEGA client. Remove the photo and confirm it is still in Drive. Rename and delete the test album.
5. Paste a public folder link with its key, open a subfolder, return to its parent and import the whole link. Test a password-protected link and an invalid key separately.
6. Open read-only, read-write and full-access test shares. Verify the available actions and the resulting files and names in the sharing account.
7. Send an invitation between disposable accounts. Accept it in MegaFish, check the contact list on both accounts and mark a notification as read.

For a failed device check, use **Places → Settings → Copy diagnostic report**.
