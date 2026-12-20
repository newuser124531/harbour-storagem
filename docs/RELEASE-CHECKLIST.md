# Release checklist

The repository starts private. Use **0.38.0** to qualify the renamed RPM before making the project public.

| Check | Acceptance |
| --- | --- |
| Package and native build | Build with the pinned ARM64 image. Inspect the package name, checksum, architecture, legacy replacement metadata and installed files. |
| Upgrade and rollback | Upgrade using `rpm -Uvh`. Check that the original package is replaced, one launcher appears and saved profiles, offline files and sync rules still work. Keep the previous tested package and a recovery plan. |
| Secure storage | Check sign-in, two-factor authentication, lock and wake, sign-out and offline access on a test account. Capture the intermittent missing system authentication prompt before promoting a build for everyday accounts. |
| Core workflows | Exercise upload, download, conflict handling, interrupted sync, media viewing and native shares on the target device. Record compatibility limits in the feature tracker. |
| Distribution contents | Verify the RPM notices and matching GPL corresponding source archive. Review current dependency security fixes, MEGA’s API and branding terms, and applicable HEVC distribution rights. |
| Publication | Review notices, source contents, release assets, instructions and repository visibility before distributing outside the private test group. |
