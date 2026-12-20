# MegaFish 0.25.0

Private preview for disposable MEGA accounts. The standard AArch64 package uses local Drive mirrors and disables FUSE.

| Area | Changes |
| --- | --- |
| Transfer progress | Parallel queues keep separate checkpoints for up to three eligible files. Saved earlier versions can continue when selected again. An interrupted one-shot folder copy can reopen the same destination from Transfers. Upload checkpoints follow the source identity and require a valid MEGA upload session. |
| Reconnect | MegaFish saves running queue state before dispatching transfers. It restores an eligible account’s queue on reconnect or reopening. An uncertain upload whose destination matches can finish without a second write. An inconclusive result requires inspection and **Allow upload retry**. |
| Files | **Sync and backup → Browse Drive from Files** opens a root mirror, copies its path or refreshes it. New default mirrors appear under `Documents/MegaFish/Drive-<handle>`. Existing pairs keep their paths. |
| Language | All 47 DeejayFish language choices cover 1,680 Qt messages. |

The [feature tracker](MegaFish-feature-tracker.md) records remaining platform limits. Native build and live Jolla checks are pending. Chat and calls remain excluded.

## Jolla acceptance checks

1. Enable **Keep download progress**, **Keep upload progress** and **Parallel transfers**. Queue at least two nonempty files, begin the queue, interrupt the connection and reopen MegaFish. Confirm that each applicable file continues from its own checkpoint. Compare checksums at the destination. Repeat in both directions and with two source files of the same size. Before the upload retry check, change one source file and confirm the old job is refused.
2. Interrupt a queued upload near completion with a saved account. Test an exact cloud match, a different file of the same size and no visible file. The exact match should finish automatically. An inconclusive job should remain in the queue until you check the destination and allow another write. Check that pausing the queue prevents it from automatically restarting after reopening.
3. Upload and download a folder with nested files. Stop after one file completes and another has partial progress. Reopen, select **Resume folder copy** in Transfers and verify that the same destination is used and completed files stay intact. If an upload outcome is inconclusive, inspect the cloud then choose **Allow upload retry**. Check that removing an interrupted task preserves completed files. Change accounts and confirm resumption stays isolated.
4. Save an earlier version, interrupt it and select the same version again. Confirm the download continues when **Keep download progress** is enabled. Check that the normal preview still opens.
5. Open **Sync and backup → Browse Drive from Files**, create a download-only mirror and use **Copy folder path**. Open the location from Files and a compatible picker, then refresh it using **Sync now**. Check that a local edit is preserved and does not upload. Repeat with an existing root pair and verify its location stays unchanged.
6. If the phone has the matching FUSE runtime and accessible `/dev/fuse`, test the optional build described below. Verify that only the connected account’s live mount appears in MegaFish, that Files can read the mounted Drive and that the mount disappears after disconnect.

For background sync diagnostics, run `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80` on the phone. For transfer diagnostics, use **Places → Settings → Copy diagnostic report**.

## Optional live mount

Build a separate checkout with `MEGAFISH_ENABLE_FUSE=yes bash tools/ci-build.sh --local` if the phone has the matching FUSE runtime. Set `MEGAFISH_FUSE_API=2` for a device with `libfuse.so.2`, or `MEGAFISH_FUSE_API=3` for a matching `libfuse3` runtime. The ARM64 build uses the corresponding development packages from the configured Sailfish repositories and checks the RPM dependency. On the phone, use a normal-user terminal and run:

```bash
/usr/libexec/harbour-megafish/megafish-live-worker --mount-drive
```

Sign in at the prompts. The helper prints the mounted `Documents/MEGA Drive-<handle>` path. Browse that folder in a compatible file manager or use **Browse Drive from Files** for the same account. Keep the terminal open while using the mount and press Ctrl-C to disconnect. The optional explicit path argument still accepts an empty owner-only folder under the device user’s home.
