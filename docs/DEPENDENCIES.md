# Dependencies and source distribution

The native build records dependency versions, the RPM inventory, linked libraries, and source hashes in `sdk-provenance.json` and the RPM’s `sdk-notices` directory. [Third-party notices](../THIRD_PARTY_NOTICES.md) describe the components and their licensing terms.

- The MEGA SDK is pinned by tag and commit. The builder checks the source hashes and applies Newuser Storage M’s transport policy before compiling the SDK. [SDK lock](../third_party/mega-sdk.lock) · [Transport patch](../third_party/patches/mega-sdk-strict-transport.patch)
- The build and packaging checks share one checksum lock for Crypto++, libsodium, and the retained libuv source. Their upstream notices ship with the RPM. [SDK archive lock](../third_party/sdk-archives.lock)
- The RAW preview helper ships with LibRaw 0.22.3 and fixes for CVE-2026-135167, CVE-2026-135176, CVE-2026-135177, CVE-2026-150694, and CVE-2026-150718. Four fixes come from upstream. Newuser Storage M adds the X-Trans buffer bounds check. The package records the patch digests. [Image lock](../third_party/image-codecs.lock) · [Patch series](../third_party/patches/libraw) · [RAW build script](../tools/build-image-codecs.sh)
- HEIC preview uses the installed Qt image readers. The media player uses the installed GStreamer decoders for HEVC. The RPM includes the RAW helper and its LibRaw library.
- Sailfish supplies Qt and system services. The standard RPM does not require FUSE. The optional read-only FUSE mirror requires a compatible runtime.
- The Harbour candidate links pinned ICU 79.1 statically into the MEGA worker. The build verifies the archive and includes its licence notices and matching source. [Harbour archive lock](../third_party/harbour-archives.lock)

- The Harbour candidate links a PDF-only MuPDF 1.28.7 build privately. The build disables document JavaScript and the additional document engines. It verifies the upstream SHA-256, retains licence and font notices, and includes the complete matching source archive. [PDF source lock](../third_party/pdf-reader.lock) · [Build flags](../tools/build-pdf-reader.sh)

## GPL corresponding source

The build stages `storagem-<version>-corresponding-source.tar.gz` and its SHA-256 file alongside the RPM. Distribute the matching archive with the RPM from the same release page and with the same download access. It contains `drivefish-source.tar.gz` with the exact Newuser Storage M source and build scripts, `mega-sdk-source.tar.gz` with the patched SDK and its submodules, and checksum-verified dependency archives in `archives/`. The source revision and builder details are recorded in `sdk-provenance.json`.

The normal pinned build is documented in [Building](BUILDING.md). Extract `drivefish-source.tar.gz` into the current directory and `mega-sdk-source.tar.gz` into a new `mega-sdk/` directory. To use the extracted source in the builder’s SDK stage, mount `drivefish/`, `mega-sdk/`, and `archives/` at `/input/app`, `/input/sdk`, and `/input/archives`. Use `drivefish/tools/ci-sdk.sh` for the SDK helpers. The SDK tree in the source archive already includes the transport patch. For the image libraries and wrapper, run `bash drivefish/tools/build-image-codecs.sh archives work output` in the documented build environment. For Harbour PDF rendering, run `bash drivefish/tools/build-pdf-reader.sh archives pdf-work pdf-output` in the same builder. Recipients may replace shared libraries with interface-compatible builds and debug their changes.

Retain each matching source archive and its notices. Review the materials after changes to dependencies, linkage, or build flags. Earlier private RPMs and their source archives include the bundled HEVC decoder and have a separate release history. [Public release checklist](CI-RELEASES.md#first-public-release)
