# Security

Report suspected security defects privately to the maintainer. Use [GitHub’s private reporting page](https://github.com/newuser124531/harbour-storagem/security/advisories/new) where enabled, or contact the maintainer privately through [their GitHub profile](https://github.com/newuser124531). Include app and Sailfish versions, a short description, and safe reproduction details using test data. Keep credentials, vault keys, and private links out of reports.

Newuser Storage M runs under its Sailjail profile. The MEGA and media helpers inherit the application’s permissions. They provide process separation within that profile. Sailfish Secrets protects remembered sessions and vault keys. The app stores its offline catalogue and protected copies in the encrypted vault. Exports and local mirrors are governed by the target filesystem and Sailfish permissions.

Cloud sync can write to both endpoints. Keep independent backups and review conflicts and uncertain transfer outcomes before retrying. Device coverage, including the intermittent Sailfish authentication prompt failure, is recorded in the [feature tracker](docs/FEATURE-TRACKER.md) and [release checklist](docs/RELEASE-CHECKLIST.md).

## Sailfish platform evidence

The official aarch64 `jolla` and `hotfixes` metadata for 5.2.0.15 and 5.2.0.23 verifies against the Jolla Releases server key with fingerprint `BE6885DC16FA9420BA2DA558CB2904D42F7DA79C`. Downloaded libcurl and GStreamer core RPMs match the SHA-256 digests in that signed metadata. Their RPM signatures identify the package signer as `5B1E398947394F23`, matching the short ID `47394F23` in the build warning. The package signer's full fingerprint still needs confirmation through a trusted Jolla source. [Official Jolla repository](https://releases.jolla.com/releases/5.2.0.23/jolla/aarch64/repodata/repomd.xml) · [RPM signature checks](https://docs.sailfishos.org/Develop/Apps/Packaging/Signing_Packages)

The two signed repository snapshots list identical RPM hashes for libcurl `8.20.0+git1-1.14.2.jolla` and GStreamer core `1.26.11+git1-1.15.2.jolla`. The GStreamer base, good, and bad plug-ins are also identical between the snapshots. Neither signed hotfix repository lists a replacement. The authenticated curl and GStreamer base source RPMs were both built on 4 June 2026. Their packaging shows no backports for the later curl CVE-2026-92392 or GStreamer CVE-2026-145198 advisories. This evidence covers the public repository packages. Verify the versions installed on the Jolla separately. [curl advisory](https://curl.se/docs/CVE-2026-92392.html) · [GStreamer advisory](https://gstreamer.freedesktop.org/security/sa-2026-0108.html)

Local builds write `dist/platform-security.txt` with package revisions, security changelog entries, local keyring information, and signature results for retained RPMs. Newuser Storage M also includes that report with the package notices.

For ordinary troubleshooting, open **Settings → About → Copy diagnostic report**. Copy it before restarting after a failure. [Privacy details](PRIVACY.md)
