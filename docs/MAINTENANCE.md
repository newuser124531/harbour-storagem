# Maintenance

## Release routine

1. Review upstream MEGA SDK releases, dependency advisories, and the supported Sailfish target. Record the exact build inputs and retain copyright and licence notices when updating dependencies. [Dependencies](DEPENDENCIES.md)
2. Run the host checks, build with the pinned image, and record Jolla results against the exact RPM. Update the changelog and feature tracker. [Building](BUILDING.md) · [Release checklist](RELEASE-CHECKLIST.md) · [Feature tracker](FEATURE-TRACKER.md)
3. Publish the matching RPM, checksums, and corresponding source on the same release page. Use a private prerelease for beta testing. [Release workflow](CI-RELEASES.md)

## Reporting problems

Include the Newuser Storage M version, Sailfish OS version, phone model, steps to reproduce, and what you expected. Open **Settings → About → Copy diagnostic report** immediately after the issue if it is relevant. If saved sign-in is blocked, pull down **Settings** on the sign-in screen to reach About. Review the report before posting. Use private reporting for suspected security problems. [GitHub Issues](https://github.com/newuser124531/harbour-storagem/issues) · [Security reporting](../SECURITY.md)
