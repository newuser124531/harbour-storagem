# Maintenance

## Release routine

1. Review upstream MEGA SDK releases, dependency advisories, and the supported Sailfish target. Record the exact build inputs and retain copyright and licence notices when updating dependencies. [Dependencies](DEPENDENCIES.md)
2. Run the host checks, build with the pinned image, and record Jolla results against the exact RPM. Update the changelog and feature tracker. [Building](BUILDING.md) · [Release checklist](RELEASE-CHECKLIST.md) · [Feature tracker](FEATURE-TRACKER.md)
3. Publish the matching RPM, checksums, and corresponding source on the same release page. Use a private prerelease for beta testing. [Release workflow](CI-RELEASES.md)

## Reporting problems

Include the Newuser Storage M version, Sailfish OS version, phone model, steps to reproduce, and what you expected. Open **Settings → About → Copy diagnostic report** immediately after the issue if it is relevant. If saved sign-in is blocked, pull down **Settings** on the sign-in screen to reach About. Review the report before posting. Use private reporting for suspected security problems. [GitHub Issues](https://github.com/newuser124531/harbour-storagem/issues) · [Security reporting](../SECURITY.md)

### Diagnose a slow saved reconnect

From the source checkout, run `bash tools/reconnect-debug.sh defaultuser@JOLLA cold`. When the script is ready, fully close and reopen Storage M, and keep the phone unlocked. Wait for the report, then repeat with `warm`, using the same account and network. The cold run skips reading the snapshot and can still refresh it after the first folder loads. The warm run uses normal cache behaviour. Both runs use the normal saved sign-in.

Compare `TREE_MS` and `TOTAL_MS`. `STAGED 1` confirms the encrypted snapshot was decrypted into the SDK's RAM directory for that run. The other timings show time spent in Sailfish Secrets, on local setup, restoring the session with MEGA, verifying the account, and opening the first folder. Run one trace at a time. If the save is skipped, include the reason, byte count, and SQLite code from the trace. The app reports these from inside its sandbox.
