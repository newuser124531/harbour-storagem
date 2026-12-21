# Publishing a private release

Build on the Mac using the pinned ARM64 image. The manually dispatched GitHub Actions workflow can also produce the same set of release artefacts. [Build guide](BUILDING.md) · [Native Sailfish RPM workflow](../.github/workflows/native-rpm.yml)

1. Update the changelog and feature tracker for the version. Keep the seven staged release files with the checkout that built them.
2. Push the built commit to private `main`. For a published release, push the lightweight `v<version>` tag at that same commit.
3. From the build checkout, run `bash tools/ci-publish.sh --draft` to stage for review or `bash tools/ci-publish.sh --publish` to publish a regular release for Harpoon.

The publisher checks the build’s version, commit, ARM64 target and file digests. It takes release notes from the changelog and verifies each GitHub asset before promoting the draft to a regular release. If an upload is interrupted, rerun the publisher from the original checkout to upload missing assets. A conflicting asset stops publication.

If GitHub reports a different asset, locate the original build or inspect the draft before publishing. Keep the matching corresponding source available alongside every RPM. [Installation with Harpoon](INSTALLATION.md) · [Dependency and licence information](DEPENDENCIES.md)
