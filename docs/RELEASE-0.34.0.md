# MegaFish 0.34.0

Local test candidate for Sailfish OS 5.2.0.15 on the Jolla Phone 2026.

- The Drive and Offline three-dot action lists have a slightly larger font and icons, a gap between actions, and a tap area at least as tall as a small Silica row.
- Appearance uses the TubeFish scales. **Icon size** defaults to **Large**. Existing choices carry over. **Reset size and spacing** resets text and spacing to Standard and icons to Large.
- Folder actions use **Set up sync**. Link actions use **Create public link**.
- New MEGA sessions use the MegaFish client name. MegaFish makes a bounded attempt to sign out its idle, unsaved password session on normal app close. Older sessions can be reviewed individually in **Settings → MEGA account → Active MEGA sessions**.

## Mac build

Run `MEGAFISH_ENABLE_FUSE=no bash tools/ci-build.sh --local` from a clean 0.34.0 checkout. The script uses the existing pinned AArch64 Docker image and stages the verified RPM in `dist/ci-release`.

## Jolla acceptance checks

1. Upgrade from 0.33.0. Confirm the existing saved sign-in resumes and its existing offline files open. Keep any existing saved profile for this check.
2. Check Drive and Offline three-dot menus with Compact spacing and Large icons. Long labels should wrap and tapping one row should activate its own action. Confirm **Set up sync** and **Create public link** on Drive.
3. In Appearance, change the icon size, reopen the app, and check the saved choice. Use **Reset size and spacing** and confirm Large icons, Standard text, and Standard list density.
4. With a separate test account, sign in by password without saving the sign-in. After Drive loads, close the app normally while online. Check from the official MEGA client whether that session ended. Forced stops and connectivity failures can leave a session active.
5. For the earlier MP4 crash, follow the [0.33.0 playback checks](RELEASE-0.33.0.md#jolla-acceptance-checks).

The [feature tracker](MegaFish-feature-tracker.md) records the separate saved sign-in recovery issue.
