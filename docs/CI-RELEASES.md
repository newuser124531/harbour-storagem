# Native builds and release artefacts

The [Native Sailfish RPM workflow](../.github/workflows/native-rpm.yml) runs on an ARM64 runner when dispatched manually. It verifies the pinned builder, SDK and archive inputs, checks the RPM and uploads the assets. Follow the [build guide](BUILDING.md) to use the existing Mac builder.

Retain the RPM and its checksum, `build-info.json`, `sdk-provenance.json`, the versioned feature tracker, and the corresponding source archive and checksum. The GPL source, patched SDK and original dependency source archives travel alongside the RPM. Check the [release checklist](RELEASE-CHECKLIST.md) before promoting a build. The workflow uploads build artefacts without publishing a GitHub release.

The entire set is required for private draft staging. The build does not tag the source or publish a release. Retain the source archive wherever you offer the corresponding RPM.
