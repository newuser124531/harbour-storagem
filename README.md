# Newuser Storage M

<img src="icons/172x172/harbour-storagem.png" width="96" height="96" alt="Newuser Storage M icon">

An unofficial Sailfish OS client for MEGA cloud storage. Browse your drive, manage transfers, and keep encrypted copies of files on your phone or memory card.

<p>
  <img src="docs/screenshots/01-drive.png" width="190" alt="Browsing Coastal Field Notes in Drive">
  <img src="docs/screenshots/02-pdf-preview.png" width="190" alt="Reading Project overview.pdf">
  <img src="docs/screenshots/03-offline.png" width="190" alt="Viewing the saved Fieldwork folder offline">
</p>

## Features

- Browse and search your drive, favourites, recent files, photos, and shared folders. Restore items from the Rubbish Bin.
- Upload, download, and organise files. Open MEGA links and receive files through Sailfish sharing.
- Preview PDFs, photos, supported Office documents, and media. Use the Sailfish cover to upload or search.
- Keep encrypted offline copies and set up two-way folder sync or camera backup.
- Switch between saved MEGA accounts, use two-factor authentication, and manage public links and File Requests.

## Installation

### Harpoon

1. Download the Harpoon RPM for your device from [Harpoon releases](https://github.com/JuhaniLehtimaeki/Harpoon/releases), then open it in Sailfish OS to install Harpoon.
2. Open Harpoon, pull down the app list, choose **Add app** and enter `https://github.com/newuser124531/harbour-storagem`.
3. Select Newuser Storage M and choose **Install** or **Update**.

### GitHub directly

Download the ARM64 RPM and its checksum from the [latest stable release](https://github.com/newuser124531/harbour-storagem/releases/latest). Verify the checksum, then open the RPM in Sailfish OS to install it.

[Installation and updates](docs/INSTALLATION.md)

## Getting started

Sign in to MEGA, open **Drive** to browse your files, and use **Offline** to manage local copies and sync. [User guide](docs/USER-GUIDE.md)

[App screenshots](docs/USER-GUIDE.md#screenshots)

## Development and maintenance

Newuser Storage M is provided as is, without warranty, to the extent permitted by applicable law. The [licence](LICENSE) sets out the warranty and liability terms.

MEGA can change its services, so compatibility takes ongoing maintenance. Please report reproducible problems through [GitHub Issues](https://github.com/newuser124531/harbour-storagem/issues). Include the app version, Sailfish OS version and steps to reproduce. Remove credentials and private account information before posting.

## Credits and licence

Newuser Storage M is an independent, unofficial, and unendorsed project. It builds on the MEGA C++ SDK, Sailfish Silica, Qt, libsodium, and LibRaw. The launcher adapts Jolla’s Sailfish icon template, and interface icons use Lucide. [Third-party notices](THIRD_PARTY_NOTICES.md)

MEGA provides the cloud service. Use is subject to MEGA’s Terms of Service, applicable licences, and law. Trademarks and media rights belong to their respective owners. [MEGA Terms of Service](https://mega.io/terms) · [MEGA SDK licence](third_party/MEGA-SDK-LICENSE)

Newuser Storage M’s original code is licensed under GPL-3.0-only. Bundled components retain their own copyright notices and licence terms. [Application licence](LICENSE) · [Copyright](COPYRIGHT) · [Corresponding source](docs/DEPENDENCIES.md#gpl-corresponding-source)

The app icon adapts Jolla’s Sailfish icon template under Creative Commons Attribution 3.0. [Artwork and attribution](docs/BRANDING.md)

## Documentation

[Documentation index](docs/README.md) · [Using Newuser Storage M](docs/USING.md) · [Developing Newuser Storage M](docs/DEVELOPING.md)

| Using Newuser Storage M | Developing Newuser Storage M |
| --- | --- |
| [Installation and updates](docs/INSTALLATION.md) | [Build and release](docs/BUILDING.md) |
| [User guide](docs/USER-GUIDE.md) | [Architecture](docs/ARCHITECTURE.md) |
| [Screenshots](docs/USER-GUIDE.md#screenshots) | [Maintenance](docs/MAINTENANCE.md) |
| [Language coverage](docs/LANGUAGES.md) | [Dependencies](docs/DEPENDENCIES.md) |
| [Compatibility](docs/COMPATIBILITY.md) | [Contributing](CONTRIBUTING.md) |
| [Privacy](PRIVACY.md) | [Security](SECURITY.md) |

[Changelog](CHANGELOG.md) · [Third-party notices](THIRD_PARTY_NOTICES.md)
