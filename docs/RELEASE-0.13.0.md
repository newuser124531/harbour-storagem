# MegaFish 0.13.0

Drive offers Search, Upload, New folder, Sort, list or grid view and selection. Ambience supplies the highlight colour. **Places → Shared** groups incoming folders, outgoing folders and public links. **Transfers** shows the live transfer, the queue and completed activity from the current session.

An existing remembered sign-in, encrypted copies and sync pairs carry over on upgrade. Files uploaded through the device picker can be queued in encrypted offline storage. The queue checks the original file when the transfer starts. An upload or download can be retried from the start of that file. Images and plain text open in MegaFish, and PDFs and video open in an installed Sailfish viewer.

## Device checks

1. Upgrade with `devel-su rpm -Uvh`. Open a nested folder, switch list and grid, and check Drive and the dock with light and dark Ambiences. Check larger text and both portrait and landscape on Jolla Phone 2026.
2. Select a test file and folder in Drive, choose **Actions → Copy to…**, then **Copy here** in a different folder. Repeat with **Move to…**. Test a name collision and verify that the displayed result agrees with the source and destination.
3. Use **Places → Shared → Outgoing** to open folder access from a row menu. Invite a test account, revise its access, then remove it. In **Links**, copy a file link with its key, copy the link and key separately, and remove a test link.
4. Open **Upload**, choose two test files from different device folders, then upload them to the displayed cloud folder. Add a separate file to the transfer queue from the pulley menu and run it from **Transfers**. Open its entry in **History**.
5. In **Sync and backup**, open the local and cloud folders for an existing pair. Verify that a test edit in each direction reaches the other side. Confirm that encrypted offline files still open after airplane mode and offline unlock.

If a test fails, use **Places → Settings → Copy diagnostic report**. Include which view was open and the step that failed.

Private preview for disposable MEGA accounts.
