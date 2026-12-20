# DriveFish for MEGA 0.36.0

Local recovery candidate for Sailfish OS 5.2.0.15 on the Jolla Phone 2026. The package uses the existing `harbour-megafish` identity and retains the existing account and vault paths on both phone and SD storage. ARM64 compilation and device checks are pending.

## Test the Sailfish prompt on the installed version

The ProMailFish `InteractionViewError` (94) and DriveFish's missing system prompt warrant checking the Sailfish authentication flow independently of either saved account. From DriveFish's sign-in screen, pull down to **Settings and diagnostics** → **Advanced diagnostics**. Pull down again to **Diagnostics**. Keep the phone unlocked. Tap **Discover storage plugins**, then **1. Create test collection**. If that succeeds, tap **2. Store public fixture**, **3. Read public fixture**, and **4. Remove test collection** in order. Wait for each result. This uses a dedicated collection and public fixture. If an operation stalls or fails, stop at that step and use **Copy diagnostic report**. Discovery by itself only verifies that the service advertises the plugins.

To capture system logs around a ProMailFish retry or a DriveFish fixture test, run from the Mac within five minutes of the attempt. Review the output before sharing it and omit any personal information.

```bash
ssh -tt defaultuser@192.0.2.10 'devel-su journalctl -b --since "5 minutes ago" -n 100 --no-pager -o short-monotonic _SYSTEMD_USER_UNIT=sailfish-secretsd.service + _EXE=/usr/bin/sailfishsecretsd + _COMM=devicelock + _COMM=polkitd + _COMM=lipstick-securi + _COMM=lipstick' </dev/tty
```

## Jolla acceptance checks

1. Close DriveFish and upgrade the existing package with `rpm -Uvh`. If the selected account reports a pending operation on this boot, restart the phone normally and unlock it with its existing device code.
2. Launch DriveFish normally. Open **Offline** and choose **Unlock offline storage**. Complete any Sailfish prompt. Open an existing offline file. If Sailfish reports the key missing, leave the encrypted files in place. Password sign-in creates a fresh MEGA session and cannot recreate the previous offline key.
3. Sign in to the same MEGA account with your password. Unlock the existing vault if needed. Use **Remember sign-in** → **Update saved sign-in**. Reopen the app and verify that the new session resumes and the old offline file still opens.
4. On a disposable profile with an offline copy, sign out from a restored MEGA session. Verify the session ends, retrying that session is disabled, and **Unlock offline storage** still opens the copy. Verify that background sync cannot use the signed-out session.
5. Verify **Remove saved sign-in** separately on a disposable profile. It explicitly removes both the saved credential and the key for that profile.

The [feature tracker](MegaFish-feature-tracker.md) records the account recovery status and the open investigation into the device prompt.
