# MegaFish 0.0.4 — download preview

The preceding release passed real graphical login, directory browsing and remote logout on the target phone. Version 0.0.4 adds native SDK single-file downloads. It remains a private disposable-account preview, not a production client.

## Build

Commit this source, run `tools/disposable-account.sh --gui-build`, then commit the generated `third_party/download-worker-artifact.json`. Build and publish with `tools/build.sh && tools/publish-private.sh --device-test`. The retained SDK and application builders are reused; no new dependency archives or SDK transport changes are required. Never replace an existing pin. If the new pin has already been committed, proceed directly to the RPM build.

## Device acceptance

Use the disposable MEGA account with a small non-sensitive sample file (for example a text file below 1 MiB). Install 0.0.4 through Harpoon and approve the additional Downloads permission. Launch normally under Sailjail. Start the MEGA account trial, sign in, and open the cloud drive or the folder containing the sample. Tap Download and keep MegaFish in the foreground until `LIVE DOWNLOAD PASS: file saved in Downloads.` appears. Sign out. Check the exported file in the phone's file manager and verify its contents match the original. Repeat with the same file name to confirm existing files are not overwritten. A failed or interrupted transfer is not a confirmed logout; revoke any remaining trial sessions in the official MEGA client.

Reports contain fixed status messages, not credentials or file names. Do not share screenshots containing account or file details. Exported files remain on the phone after sign-out and are not protected by Sailfish Secrets. See `SECURITY.md` for residual risks.

## Limitations

One file at a time, up to 16 MiB, and only while the app is active. No upload, streaming playback, offline synchronisation, automatic retry, resume, folder download, persistent real session or primary-account approval. Native transfer completion and the additional Sailjail permission require target-device validation. The graphical Qt application has not been built in the host test environment.
