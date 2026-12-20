# MegaFish 0.20.0

Private preview for disposable MEGA accounts.

- **Office reader.** Open **Preview** in Drive or Offline. When Calligra is unavailable or cannot render the file, MegaFish reads DOCX, ODT, XLSX, ODS, PPTX and ODP itself. Choose **Read document text** to switch manually. The reader shows text and stored cell values in private RAM. Formatting, charts, images, macros and formula recalculation require a full office application. Legacy DOC, XLS and PPT continue to use Calligra. PDF continues to use the Sailfish Documents PDF component.
- **Version history.** Open an earlier version's menu, choose **Permanently delete this version**, and allow the Sailfish countdown to finish. MegaFish checks that the older version belongs to the displayed file. The list refreshes after deletion.
- **Meeting invitations.** Open **Places → MEGA chat and calls**, then pull down and choose **Join from meeting link**. Paste the invitation to open it in Sailfish Browser. A meeting URL sent through **Share → Open MEGA link in MegaFish** opens the same review page. The separate chat window also offers **Open in browser**.
- **Chat and Drive mount.** Messages and calls use the separate MEGA web session. Native chat history, messaging and calling require a MEGAchat port. The read-only Cloud Drive mount is provided by an optional FUSE build and requires the matching runtime on the phone. The standard RPM has no FUSE dependency.

## Device checks

1. Reconnect a disposable account and preview a DOCX, XLSX, ODS or ODT file. Use **Read document text** and confirm that text and several cached sheet values match. Save a file offline, switch on airplane mode and reopen it. Preview a PDF with Sailfish Documents installed.
2. Upload two versions of a disposable file. Save a copy of each, then delete the earlier version from **Version history**. Check that the current file still opens and the earlier version leaves the list.
3. Open a meeting invitation through **Join from meeting link** and through Sailfish Share where available. Join using the MEGA page. Exercise the **Open in browser** action from the chat window.
4. If account switching or unattended sync has yet to be tested following an upgrade, follow the [0.17.0 device checks](RELEASE-0.17.0.md) for these two features.

Use **Places → Settings → Copy diagnostic report**. To inspect unattended sync, run `journalctl --user -b -u harbour-megafish-sync.service --no-pager -n 80`. If SSH cannot read the user journal, run `devel-su journalctl -b _SYSTEMD_USER_UNIT=harbour-megafish-sync.service --no-pager -n 80`.
