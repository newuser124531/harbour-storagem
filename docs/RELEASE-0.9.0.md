# MegaFish 0.9.0 — Editorial workspace and remembered sign-in

Private development candidate. Use only a disposable account and non-sensitive sample files. The production-account security qualification remains incomplete.

## What's new

- A dedicated Home dashboard and Menu hub with real account plan, quota, storage and rubbish usage when available from the SDK.
- Notch-aware custom header and navigation with Home, Drive, Media and Menu, preserving Sailfish's native page gestures and dialogs.
- Editorial and ambience styles, persistent density preferences, list/grid Drive views, file-type icons, richer file metadata and grouped item actions.
- Explicit remembered sign-in: the worker exports a session credential only after confirmed local logout and successful process exit. Sailfish Secrets stores that credential in an owner-only, device-relocked SQLCipher collection. The account password is never saved. Unlock a saved session using the sign-in page. Sign out to revoke the remote session and remove its local credential; removing a saved sign-in alone does not revoke it remotely.
- Transfer activity for the current in-memory session. The existing 64 MiB per-file and private RAM bounds remain, with one active transfer at a time.
- Authenticated streaming vault envelope and regression tests. This is backend groundwork only; there is no offline files or synchronisation feature exposed in this candidate.

## Acceptance

1. Launch from the Sailfish launcher. Check that sign-in is visible and the custom header and bottom navigation avoid the notch and bottom cutout. Use a disposable account. Paste email and password from another application within the existing five-minute app-switch window.
2. Verify Home recents and storage card. Verify Menu values against the official MEGA client. Unavailable account details must show an unavailable state, not a fabricated quota.
3. Browse Drive; switch list/grid, change density and style in Settings, search, sort, inspect file information, use both long press and the three-dot action control, create a folder, rename/copy/move a sample file and restore an item from rubbish. Media currently browses photo files in a grid with type icons, not a thumbnail timeline.
4. Upload and download sample files and verify the transfer activity page. Confirm no existing local file is overwritten.
5. In Menu, choose Remember sign-in and confirm. Complete any system authentication prompts. The app returns to sign-in after local suspension. Select Unlock saved session and authenticate. Verify browsing works after restoration.
6. Close/reopen the app, lock/unlock the phone, and repeat saved-session restoration. Check screen-off and touch-lock behaviour and verify that credentials are not displayed in the cover or report. Verify a cancelled system prompt, expiry and remote revocation in the official client.
7. Sign out; confirm that remote logout succeeds and the local saved credential disappears. If an operation is interrupted or its outcome uncertain, inspect remote sessions in the official client. Follow recovery instructions; do not retry a possibly in-flight secure-storage mutation on the same boot.

## Remaining release requirements

Production-account security qualification; actual native device authentication, session revocation and lock tests; persistent encrypted offline files and recursive folders; sync and camera backup; authenticated media thumbnails and previews; a persistent large-file transfer queue with independent cancellation; sharing, native share provider and system file integration; complete visual validation and performance checks.

No virtual filesystem or third-party system integration is registered. The source update does not broaden Sailjail permissions.
