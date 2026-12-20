# MegaFish 0.0.4.1 — upload and folder creation preview

The previous graphical login, browsing, logout and download trial was accepted by the developer on the target phone. This release adds two explicit cloud-write operations without increasing Sailjail permissions. It remains a private disposable-account preview.

## Build

Commit the source, run `tools/disposable-account.sh --gui-build`, commit the new `third_party/upload-worker-artifact.json` pin, then run `tools/build.sh` and `tools/publish-private.sh --device-test`. The existing SDK objects and application builder are reused. The new worker must be rebuilt and pinned; old worker pins must not be substituted.

## Acceptance

1. Put a non-sensitive, uniquely named text file smaller than 16 MiB in the phone's Downloads directory. Keep an original copy for comparison. Launch normally, acknowledge the disposable account and sign in.
2. Open the cloud drive. Create a uniquely named test folder; expect `LIVE CREATE FOLDER PASS.` followed by a directory refresh. Open the new folder.
3. Enable **Upload from Downloads**, select the sample file or enter its exact basename, and tap **Upload to this folder**. Expect `LIVE UPLOAD PASS: cloud file confirmed.` followed by a directory refresh. Check the original remains present. Verify the uploaded contents in the official MEGA client. Do not modify the folder concurrently.
4. Try the same filename again. Expect refusal, not a successful write. Try a duplicate folder name; expect refusal. Confirm oversized files and symlinks are rejected locally. Verify the original cloud file is unchanged. The SDK name check is not an atomic remote collision guarantee.
5. Sign out and verify `LIVE REMOTE LOGOUT PASS.`. If a cloud mutation was interrupted or a session was not revoked, check the official client before retrying and revoke any remaining trial session.

Keep filenames and file contents out of shared diagnostics. Do not use the primary account. Uploads and downloads remain single-file operations limited to 16 MiB, and real session persistence is disabled. See SECURITY.md for limitations.
