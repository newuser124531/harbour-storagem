# MegaFish 0.26.0

Private preview for disposable MEGA accounts. The standard AArch64 package includes photo decoders and disables FUSE.

| Area | Changes |
| --- | --- |
| Image previews | View HEVC-based HEIC and supported camera RAW in Drive and Offline files. RAW uses an embedded preview when available and can decode supported sensor data. Animated GIF keeps the existing limits. The new decoder handles input up to 160 MiB and source dimensions up to 64 megapixels within its memory and time limits. |
| Reconnect | For files queued for upload or included in a one-shot folder copy, the worker completes local staging before asking to start the cloud upload. MegaFish persists the intent before allowing it to start. An interruption during staging can retry automatically. After authorization, MegaFish reconciles an unconfirmed upload with its cloud destination and asks for explicit retry if the result is inconclusive. |
| Files | **Sync and backup → Browse Drive from Files → Choose cloud folder** creates a download-only mirror for a selected folder. Use the same page to open the local location, copy its path or refresh it. An optional FUSE build provides live read-only access where the device and picker support the mount. |
| Language | All 47 DeejayFish language choices cover 1,681 Qt messages. |

The [feature tracker](MegaFish-feature-tracker.md) records implementation and external limits. Native build, device acceptance and primary-account qualification are pending. Chat and calls remain excluded.

## Jolla acceptance checks

1. Open a HEIC photo, a camera RAW file and an animated GIF from Drive. Repeat from Offline files. Test a DNG without an embedded preview and check that switching between photos works. Check that HEIC rotation is correct and that leaving a preview cleans up the private staging data.
2. Start a queued upload large enough for a visible **Copying** phase. Interrupt MegaFish during that phase, reopen it and confirm the same queue item can start without an uncertain-upload prompt. Repeat after the cloud upload has started. Verify that an exact match completes automatically and an inconclusive case remains queued. Test parallel uploads and an interrupted folder upload separately.
3. Drop the network during an active transfer and reconnect while MegaFish remains open. Confirm progress resumes without adding a second cloud item. Repeat by closing and reopening the app, and verify that pausing the queue prevents automatic resumption.
4. Choose a nested cloud folder in **Browse Drive from Files**. Refresh it, copy its path and open it from Files and a compatible picker. Check that a local edit remains local under download-only sync and that existing pairs keep their current paths.
5. On a device with a matching FUSE runtime and access to `/dev/fuse`, qualify the optional live mount using the [mount instructions](RELEASE-0.25.0.md#optional-live-mount). Check that read-only files open from a compatible picker and that disconnecting removes the live mount.
6. Before using a primary account, complete the [0.23.0 account and device checks](RELEASE-0.23.0.md#jolla-acceptance-checks) and the [0.24.0 sync and reconnect checks](RELEASE-0.24.0.md#jolla-acceptance-checks) on this build. Record failures against the same RPM.

For transfer diagnostics, use **Places → Settings → Copy diagnostic report**. For background sync, run `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80` on the phone.
