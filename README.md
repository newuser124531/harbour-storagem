<p align="center"><img src="icons/256x256/harbour-drivefish-for-mega.png" width="112" alt="DriveFish for MEGA icon"></p>

# DriveFish for MEGA

DriveFish for MEGA is an independent, native Sailfish OS client for MEGA cloud storage. It runs on ARM64 and uses Sailfish Silica for navigation, file actions and settings.

## Use DriveFish

- Browse and search your drive, recent files, favourites, photos, shared folders and the Rubbish Bin.
- Upload, download and organise files. View supported documents, photos and media, and open MEGA links through Sailfish.
- Keep encrypted offline copies on the phone or a microSD card. Configure two-way folder sync or camera backup where supported.
- Use MEGA two-factor authentication, switch between saved accounts and manage links and File Requests.

**Release status.** `harbour-drivefish-for-mega` is a private release candidate for Sailfish OS 5.2 on ARM64. It installs as a separate app with its own sign-in and storage. Jolla installation, Sailfish sharing and intermittent system authentication remain under qualification. See the [release checklist](docs/RELEASE-CHECKLIST.md) and [feature tracker](docs/FEATURE-TRACKER.md).

## Install

Download the matching ARM64 RPM and checksum from [GitHub Releases](https://github.com/newuser124531/drivefish-for-mega/releases) when a build is available. Close DriveFish before installing or upgrading. The [installation guide](docs/INSTALLATION.md) covers Harpoon, sign-in and device checks.

## Documentation

| Using DriveFish | Developing DriveFish |
| --- | --- |
| [Installation and updates](docs/INSTALLATION.md) | [Build and release](docs/BUILDING.md) |
| [User guide](docs/USER-GUIDE.md) | [Architecture](docs/ARCHITECTURE.md) |
| [Privacy](PRIVACY.md) | [Dependencies and source distribution](docs/DEPENDENCIES.md) |
| [Feature tracker](docs/FEATURE-TRACKER.md) | [Publishing a release](docs/CI-RELEASES.md) |
| [Security](SECURITY.md) | [Contributing](CONTRIBUTING.md) |

[Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)

## Credits and licence

DriveFish for MEGA is independent of MEGA Limited and Jolla. MEGA provides the cloud service. Its trademarks and service terms remain applicable. The app uses the official [MEGA C++ SDK](https://github.com/meganz/sdk) and Sailfish Silica. The original application code is licensed under [GPL-3.0](LICENSE). Bundled components keep their own licences. See [copyright](COPYRIGHT) and [third-party notices](THIRD_PARTY_NOTICES.md).
