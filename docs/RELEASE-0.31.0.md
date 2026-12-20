# MegaFish 0.31.0

Private preview for disposable MEGA accounts. The standard AArch64 build keeps FUSE disabled.

- **Appearance** offers TubeFish and DeejayFish sizing. TubeFish is the default. Compact tightens file rows and the two-column Actions page.
- **Drive and Offline** share file rows with a three-line filename limit. The three-dot button opens Actions directly, where the name is shown in full. Tap a saved folder to browse it and tap a supported saved file to open its private viewer.
- **Previews** use scaled decoding for larger JPEGs. The RPM declares the Sailfish Qt Multimedia runtime used for MP4 playback. Large online media can stream. Previewing offline media depends on the available private memory. Common source files use a read-only syntax-coloured viewer with JSON validation, up to 256 KiB.
- **Offline storage** reports free space on the phone and mounted SD cards. The slider sets the existing phone vault’s quota and leaves a 20 GiB reserve on that volume. SD-card figures show available space on those cards. To use an earlier release that caps the vault at 4 GiB, first reduce the quota to 4 GiB or less.

## Jolla acceptance checks

1. In **Drive → Settings → Appearance**, switch between TubeFish and DeejayFish. Compare Small, Standard and Large in both profiles and use Compact on a file with a long name.
2. Open the three-dot Actions menu in Drive and Offline. Verify the full filename in Actions and Details and the three-line limit in the lists. Verify press-and-hold still selects in Drive.
3. Open a camera JPEG above 12 megapixels and a regular H.264/AAC MP4. Repeat with offline copies and with a larger streamed video. Open Python, LaTeX, Markdown and malformed JSON files in MegaFish.
4. In **Offline → Offline storage**, verify phone free space, plug in a compatible SD card, reopen the dialog and check its free space. Move the slider, save, and reopen it. Browse a saved folder and open a single saved file directly from the Offline root.
5. Read the [feature tracker](MegaFish-feature-tracker.md) and complete the [feature acceptance checks](RELEASE-0.26.0.md#jolla-acceptance-checks) before everyday use.

For diagnostics, use **Copy diagnostic report** in the Settings pulley or run `devel-su journalctl -b _EXE=/usr/bin/harbour-megafish --no-pager -n 80` on the phone.
