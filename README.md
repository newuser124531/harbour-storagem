# DriveFish M

<img src="icons/256x256/harbour-drivefishm.png" width="96" alt="DriveFish M icon">

An unofficial Sailfish OS client for MEGA cloud storage. Browse your drive, manage transfers, and keep encrypted copies of files on your phone or memory card. [Screenshots](docs/USER-GUIDE.md#screenshots)

## Features

- Browse and search your drive, favourites, recent files, photos, and shared folders. Restore items from the Rubbish Bin.
- Upload, download, and organise files. Open MEGA links and receive files through Sailfish sharing.
- Preview supported images, documents, and media.
- Keep encrypted offline copies and set up two-way folder sync or camera backup.
- Switch between saved MEGA accounts, use two-factor authentication, and manage public links and File Requests.

## Installation

**Harpoon.** Install the matching Sailfish RPM from [Harpoon Releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases). In Harpoon, choose **Add app**, paste `https://github.com/newuser124531/drivefishm`, then choose **Install**. Enable prereleases for the entry to receive test builds. [Private repository access](docs/INSTALLATION.md#harpoon)

**GitHub.** Download the `harbour-drivefishm-…aarch64.rpm` and its matching `.sha256` file from [DriveFish M Releases](https://github.com/newuser124531/drivefishm/releases). Verify the checksum, then open the RPM in Sailfish to install it. [Manual installation and upgrades](docs/INSTALLATION.md#from-github)

## Getting Started

Sign in to MEGA, open **Drive** to browse your files, and use **Offline** to manage local copies and sync. [User guide and screenshots](docs/USER-GUIDE.md)

## Development and maintenance

I want to be transparent about my work on this app.

- I developed my contributions with AI assistance.
- My profession is outside software development.
- I will maintain and update DriveFish M.

That disclosure applies to my contributions.

DriveFish M is provided as is, without warranty, to the extent permitted by applicable law. The licence sets out the warranty and liability terms. [GNU GPL, sections 15–17](LICENSE)

MEGA can change its services, so compatibility takes ongoing maintenance. Please report reproducible problems through [GitHub Issues](https://github.com/newuser124531/drivefishm/issues). [Maintenance and reporting](docs/MAINTENANCE.md)

## Credits and licence

DriveFish M is an independent, unofficial, and unendorsed project. It builds on the MEGA C++ SDK, Sailfish Silica, Qt, libsodium, and LibRaw. The launcher adapts Jolla’s Sailfish icon template, and interface icons use Lucide. [Third-party notices](THIRD_PARTY_NOTICES.md)

MEGA provides the cloud service. Use is subject to MEGA’s Terms of Service, applicable licences, and law. Trademarks and media rights belong to their respective owners. [MEGA Terms of Service](https://mega.io/terms) · [MEGA SDK licence](third_party/MEGA-SDK-LICENSE)

DriveFish M’s original code is licensed under GPL-3.0-only. Bundled components retain their own copyright notices and licence terms. [Application licence](LICENSE) · [Copyright](COPYRIGHT) · [Corresponding source](docs/DEPENDENCIES.md#gpl-corresponding-source)

## Documentation

| Using DriveFish M | Developing DriveFish M |
| --- | --- |
| [Installation and updates](docs/INSTALLATION.md) | [Build and release](docs/BUILDING.md) |
| [User guide](docs/USER-GUIDE.md) | [Architecture](docs/ARCHITECTURE.md) |
| [Screenshots](docs/USER-GUIDE.md#screenshots) | [Maintenance](docs/MAINTENANCE.md) |
| [Language coverage](docs/LANGUAGES.md) | [Dependencies](docs/DEPENDENCIES.md) |
| [Compatibility](docs/COMPATIBILITY.md) | [Contributing](CONTRIBUTING.md) |
| [Privacy](PRIVACY.md) | [Security](SECURITY.md) |

[Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
