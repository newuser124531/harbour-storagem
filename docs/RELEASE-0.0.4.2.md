# MegaFish 0.0.4.2 — cloud management preview

Private disposable-account prerelease. The preceding upload and folder-creation acceptance was reported successful. This update supports renaming files and folders, moving them into another folder on the displayed page or into the parent folder, and moving them to the Rubbish Bin after explicit confirmation. It does not permanently delete, browse or restore rubbish items. Names must be valid and collision checks are best effort, not transactional. No new permissions or real session persistence. The 16 MiB transfer limit remains.

## Acceptance

Create two disposable folders and upload a non-sensitive sample file. Rename the file, move it into a sibling folder, verify contents, move it to the parent and then into the Rubbish Bin. Check that a duplicate rename or move is refused, that the directory refreshes, and that sign-out succeeds. Verify rubbish contents and restore via the official MEGA client. Do not use your primary account. If a mutation is interrupted or fails ambiguously, inspect the cloud destination before retrying. Review remote sessions after an unconfirmed logout.

Build the revised worker with `tools/disposable-account.sh --gui-build`, commit its new `third_party/manage-worker-artifact.json`, then use `tools/build.sh` and `tools/publish-private.sh --device-test`. Retain the earlier artifact pins. Actual target build, live cloud-management validation, provenance and isolation qualification remain outstanding.
