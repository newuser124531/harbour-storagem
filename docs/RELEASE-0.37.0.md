# DriveFish for MEGA 0.37.0

Local test candidate for Sailfish OS 5.2.0.15 on the Jolla Phone 2026. Upgrade the existing `harbour-megafish` package with `rpm -Uvh`.

## About and support report

**Settings → About** shows the app version and installed RPM build, Sailfish OS, architecture and Qt version. **Copy diagnostic report** copies that information, the UTC capture time, phone uptime, display and touch-lock state, the secure-storage journal state, and up to 30 recent secure-storage events from the current app run. The report uses operation labels and numeric result codes. It excludes credentials, account identifiers, file names and paths, and raw system logs. Copying writes to the clipboard. It does not open secure storage or run a test.

Open Settings from Drive after signing in. From the sign-in screen, pull down **Settings and diagnostics** → **About**. The Settings pulley also offers **Copy diagnostic report**. **Advanced diagnostics** in About opens the existing separate secure-storage test.

## Jolla acceptance checks

1. Install the upgrade and open About. Compare its app and RPM versions with `rpm -q harbour-megafish` on the phone. Tap **Copy diagnostic report** and paste it somewhere private to check it includes the build and capture time.
2. From the sign-in screen, open About and copy a report without signing in. Verify the clipboard gives the expected build and device state. The report should also work when saved sign-in is blocked.
3. If the missing authentication prompt recurs, copy the report right after the failed attempt, before closing DriveFish or restarting the phone. An interactive read failure should show its numeric code or a timeout. The report's journal line should show `pending on this boot: yes` if recovery is blocked by an unfinished mutation. For a system-side trace, use the [Sailfish prompt diagnostic](RELEASE-0.36.0.md#test-the-sailfish-prompt-on-the-installed-version).

The [feature tracker](MegaFish-feature-tracker.md) records the open Sailfish prompt issue.
