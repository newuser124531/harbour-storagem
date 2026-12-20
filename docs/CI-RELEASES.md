# Publishing a private release

Build on the Mac using the pinned ARM64 image. The manually dispatched GitHub Actions workflow can also produce the same set of release artefacts. [Build guide](BUILDING.md) · [Native Sailfish RPM workflow](../.github/workflows/native-rpm.yml)

1. Keep the seven files from `dist/ci-release` with the checkout that built them. Include a heading for the version in the changelog and update the feature tracker.
2. Push the built commit to private `main`. For a published release, push the lightweight `v<version>` tag at that same commit.
3. From the build checkout, run `bash tools/ci-publish.sh --draft` to stage for review or `bash tools/ci-publish.sh --publish` to publish a regular release for Harpoon.

The publisher checks the local manifest and both checksum files. It uses the version's changelog entry for release notes and compares uploaded assets with the build checksums before publishing. If an upload is interrupted, rerun the publisher from the original checkout. It uploads missing assets to the draft and stops if an existing asset differs.

If GitHub reports a different asset, locate the original build or inspect the draft before publishing. Keep the matching corresponding source available alongside every RPM. [Installation with Harpoon](INSTALLATION.md) · [Dependency and licence information](DEPENDENCIES.md)
