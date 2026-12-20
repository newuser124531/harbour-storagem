# Release checklist

The repository is private. Use **0.38.4** to qualify the standalone RPM before making the project public.

| Check | Acceptance |
| --- | --- |
| Package and native build | Build with the pinned ARM64 image. Inspect the package name, checksum, architecture, independent package metadata and installed files. |
| Fresh installation and coexistence | Check a fresh install and upgrade from 0.38.3. On upgrade, confirm saved sign-in, offline files, queued transfers and sync settings still work. Check both packages remain installed if the earlier application is present. |
| Secure storage | Check sign-in, two-factor authentication, lock and wake, sign-out and offline access on a test account. Capture the intermittent missing system authentication prompt before promoting a build for everyday accounts. |
| Share and link chooser | With DriveFish closed, select it for a public MEGA link from an app that opens URLs externally. Share a link from Sailfish Browser, then share files from Gallery or File Browser. Repeat with DriveFish running and check the appropriate review opens before import or upload. |
| Core workflows | Exercise upload, download, conflict handling, interrupted sync, media viewing and native shares on the target device. Record compatibility limits in the feature tracker. |
| Distribution contents | Verify the RPM notices and matching GPL corresponding source archive. Review current dependency security fixes, MEGA’s API and branding terms, and applicable HEVC distribution rights. |
| Publication | Verify the tag points to the built commit. Check that the published release includes the ARM64 RPM and the six matching artefacts. Refresh Harpoon using an account with access to the repository. |
