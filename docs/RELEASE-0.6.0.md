# MegaFish 0.6.0 — native workspace and transfer improvements

Private development preview. Use a disposable account and non-sensitive files. The existing foreground-only session policy and security limits remain.

## Changes

- Compact native Silica file rows and press-and-hold context menus.
- Expandable contextual file management, including copy, move and recoverable rubbish operations.
- SDK-reported transfer progress, percentage and speed.
- Up to 64 MiB per file, subject to private RAM availability, with a longer transfer deadline.

## Acceptance

Install the private prerelease through Harpoon. Sign into a disposable account. Browse folders, open a context menu, download a file, rename a sample file, copy or move it into another visible folder, and move a test item to rubbish and restore it. Exercise both upload and download with a non-sensitive file larger than 16 MiB and smaller than 64 MiB, observing progress and checking the completed content. Confirm that an existing local file is not overwritten. Sign out. If an operation is interrupted, check the affected destination and revoke any remaining session in the official client.

This is not a production release. Persistent real sign-in, unrestricted transfers, background transfers, sharing, offline synchronisation and independent security qualification are not complete.
