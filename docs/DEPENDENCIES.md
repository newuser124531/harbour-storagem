# Dependencies and source distribution

The native build records dependency versions, the RPM inventory, linked libraries and source hashes in `sdk-provenance.json` and the RPM’s `sdk-notices` directory. [Third-party notices](../THIRD_PARTY_NOTICES.md) describe the components and their licensing terms.

- The MEGA SDK is pinned by tag and commit in [mega-sdk.lock](../third_party/mega-sdk.lock). [The transport patch](../third_party/patches/megafish-sdk-v10.22.0-strict-transport.patch) is applied during the build.
- Crypto++, libsodium and the historical libuv archive are checked by SHA-256. The builder packages their upstream notice files.
- [image-codecs.lock](../third_party/image-codecs.lock) pins libheif, libde265 and LibRaw. The [image build script](../tools/build-image-codecs.sh) controls the compiled decoders and optional components.
- Sailfish supplies Qt and system services. The standard RPM does not require FUSE. The optional read-only FUSE mirror requires a compatible runtime.

## GPL corresponding source

The build stages `drivefish-for-mega-<version>-corresponding-source.tar.gz` and its SHA-256 file alongside the RPM. Distribute the matching archive with the RPM from the same release page and with the same download access. It contains `drivefish-source.tar.gz` with the exact DriveFish source and build scripts, `mega-sdk-source.tar.gz` with the patched SDK and its submodules, and checksum-verified dependency archives in `archives/`. The source revision and builder details are recorded in `sdk-provenance.json`.

The normal pinned build is documented in [Building](BUILDING.md). Extract `drivefish-source.tar.gz` into the current directory and `mega-sdk-source.tar.gz` into a new `mega-sdk/` directory. To use the extracted source in the builder’s SDK stage, mount `drivefish/`, `mega-sdk/` and `archives/` at `/input/app`, `/input/sdk` and `/input/archives`. Use `drivefish/tools/ci-sdk.sh` for the SDK helpers. The SDK tree in the source archive already includes the transport patch. For the image libraries and wrapper, run `bash drivefish/tools/build-image-codecs.sh archives work output` in the documented build environment. Recipients may replace the shared libraries with interface-compatible builds and debug their changes.

Retain each matching source archive and the notices. Changes to dependencies, linkage or build flags require revisiting the notices and source material. Review the provider’s current API and brand terms and the applicable HEVC distribution rights before public binary distribution.
