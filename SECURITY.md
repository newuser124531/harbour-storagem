# Security

Report suspected security defects privately to the maintainer. Use [GitHub’s private reporting page](https://github.com/newuser124531/drivefish-for-mega/security/advisories/new) where enabled, or contact the maintainer privately through [their GitHub profile](https://github.com/newuser124531). Include app and Sailfish versions, a short description and safe reproduction details using test data. Keep credentials, vault keys and private links out of reports.

DriveFish runs under its Sailjail profile. The MEGA and media helpers inherit the application’s permissions. They provide process separation within that profile. Sailfish Secrets protects remembered sessions and vault keys. The app stores its offline catalogue and protected copies in the encrypted vault. Exports and local mirrors are governed by the target filesystem and Sailfish permissions.

Cloud sync can write to both endpoints. Keep independent backups and review conflicts and uncertain transfer outcomes before retrying. Device coverage, including the intermittent Sailfish authentication prompt failure, is recorded in the [feature tracker](docs/MegaFish-feature-tracker.md) and [release checklist](docs/RELEASE-CHECKLIST.md).

For ordinary troubleshooting, open **Settings → About → Copy diagnostic report**. Copy it before restarting after a failure. [Privacy details](PRIVACY.md)
