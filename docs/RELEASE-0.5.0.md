# MegaFish 0.5.0 — cloud workspace preview

Use only a disposable account and non-sensitive sample files. No real-session persistence. Strict TLS, the foreground-only worker, private RAM-backed cache, 16 MiB transfer limit and explicit remote logout remain.

## What's new

- Automatic cloud drive opening after login and node fetch.
- Paginated cloud-wide file and folder name search; open actual locations.
- Add/remove favourites, recent files by modification time and photo-file browsing.
- Folder sorting by name, reverse name, size or modification time.
- Copy into a visible destination folder or the parent.
- Move up to eight displayed items to Rubbish Bin after confirmation.
- Browse top-level rubbish; restore to original folder or explicitly to cloud root.
- Simplified landing page, navigation and collapsible diagnostics.

Search excludes incoming shares, vault and rubbish. Photos is a file list, not a thumbnail gallery. Collision checks are not atomic. Batch operations are sequential and may partially complete. No permanent deletion. Persistent real login, unrestricted destination selection, a transfer queue and production security qualification remain outstanding.

## Consolidated device acceptance

Install through Harpoon. Sign into a disposable account (including MFA if enabled). Verify automatic Cloud Drive opening, search and open location, favourites, Recent and Photos, and sorting. Copy a sample file, move two sample items to Rubbish Bin, restore them, and check name-collision refusal. Verify a small upload and download and sign out. Copy only the generic development report. After an interrupted operation inspect the cloud folder and revoke leftover trial sessions in the official client.

A successful CI build does not establish device acceptance.
