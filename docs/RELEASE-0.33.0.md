# MegaFish 0.33.0

Local test candidate for Sailfish OS 5.2.0.15 on the Jolla Phone 2026. The standard ARM64 package builds with FUSE disabled.

- Drive and Offline file names and three-dot action labels use `Theme.fontSizeMedium`. Supporting text uses `Theme.fontSizeSmall`. The appearance preset scales both sizes. Compact spacing remains available.
- The HTML navigator approximates Sailfish typography. The installed app records the resolved Silica sizes, applied sizes and row heights in `MEGAFISH_TYPOGRAPHY` journal entries. Preset values 0, 1 and 2 are Small, Standard and Large.
- An app-private process decodes audio and video. If software video playback fails before the first frame, a fresh process tries the system decoder selection. If playback fails, the preview shows its existing recovery screen. Swiping back or locking protected content closes the decoder and releases the preview. `MEGAFISH_MEDIA` journal entries record decoder mode and outcome.

## Mac build

Run `MEGAFISH_ENABLE_FUSE=no bash tools/ci-build.sh --local` from a clean 0.33.0 checkout. The script uses the existing pinned AArch64 Docker image and writes the verified RPM and its checksum to `dist/ci-release`.

## Jolla acceptance checks

1. Update the app, reopen it and choose Standard in Appearance. Compare Drive file rows and the three-dot list on the same file. Check both again with Small and Large, and switch to Compact spacing. Capture a screenshot of each view and the native typography entries if the sizes still look different.
2. From Drive, open a short known-good H.264/AAC MP4, tap Play, then pause, resume and seek in both directions. Repeat with the file that previously crashed and with an encrypted offline copy of each.
3. Swipe back during playback and reopen the file. While playing an offline copy, lock the phone and confirm the preview closes. Try an ordinary corrupt MP4 and confirm you can still return to Drive or Offline after the error.
4. Play a known-good audio file to check the shared media path.

Run the following from the Mac after the checks.

```bash
ssh -tt defaultuser@192.0.2.10 'rpm -q harbour-megafish; devel-su journalctl -b -o cat --no-pager | grep -E "MEGAFISH_(TYPOGRAPHY|MEDIA)" | tail -n 60' </dev/tty
```

The [feature tracker](MegaFish-feature-tracker.md) records current coverage and the pending platform checks.
