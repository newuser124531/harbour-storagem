# MegaFish 0.0.3.2 — disposable graphical account trial

The separate CLI experiment passed real login, read-only drive enumeration, volatile session export, restoration in a fresh SDK instance, logout and rejection of the revoked token on Sailfish OS. This version connects the same hardened SDK and corrected asynchronous login state handling to a native Silica page. The graphical integration itself is not yet device qualified.

## Scope

- Explicit disposable-account opt-in, masked email/password and MFA fields, private pipe protocol.
- Fetch nodes after login; browse root and folders, parent navigation and 24-item pagination. No download, upload, share, rename, delete or real session persistence.
- Remote logout is considered successful only after the SDK callback, logged-out state and normal worker exit. Abandoning the trial or backgrounding terminates the worker and may leave a remote session. Revoke it through the official client.
- The demo workflow remains available for encrypted-storage testing. The trial does not reuse the public token or collection.

## Build

Run `tools/disposable-account.sh --gui-build` from a clean committed 0.0.3.2 checkout. It reuses the retained hardened SDK build, runs offline trial regressions, compiles only the new target and records a local artifact pin. Commit the generated `third_party/live-worker-artifact.json`, then run `tools/build.sh` and `tools/publish-private.sh --device-test`. A local pin is not independent provenance. No SSH credential prompts are triggered in GUI-build mode.

## Device acceptance

Open from the regular app launcher. Select **Disposable MEGA account trial** and acknowledge the restriction. Use an empty disposable account; a non-sensitive sample folder/file can be placed there using the official client. Sign in, complete MFA if enabled, open the drive, navigate a folder and back, then sign out. Copy the trial report, which contains only fixed status messages. Expect `LIVE LOGIN AND NODE FETCH PASS`, `LIVE DIRECTORY PASS`, `LIVE REMOTE LOGOUT PASS`.

On a separate trial, background the app while active; confirm that the worker is stopped and account metadata is no longer shown. Revoke any remaining remote sessions through the official client, even if the worker was stopped normally but remote logout was not confirmed. Never share actual credentials, filenames, session material, or a screenshot containing account information.

## Security status

The worker and GUI run under the same application user/sandbox. The disposable account trial is not production approval. Physical lock enforcement, provenance, RPM authenticity, real token persistence, MFA on a live account, crash/cache handling and memory/keyboard/swap isolation are not independently validated. No additional app permissions, system services, or privileged runtime operations have been added.
