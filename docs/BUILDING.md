# Building and releasing

Use the existing ARM64 Sailfish builder image `ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64:5.2.0.15` on the Mac. Run `bash tools/ci-build.sh --local` from a clean source checkout. The script verifies the installed image ID, uses `--pull=never`, and installs build dependencies from its configured Sailfish repositories inside disposable containers.

Run `bash tools/test.sh` for host checks and `python3 tools/check-translations.py --require-all` for catalogue coverage. The RPM build also checks QML with the target Qt and runs native protocol, document reader and vault fixtures. Install an actual RPM on a Jolla to verify the upgrade and workflows.

Build artefacts are staged under `dist/ci-release`. Retain the RPM, SHA-256 files, SDK provenance, feature tracker and the GPL corresponding source. The native GitHub Actions workflow can be dispatched manually to build the same artefacts. Follow the [release checklist](RELEASE-CHECKLIST.md).

The standard RPM has no FUSE dependency. For the optional read-only mount, build with `DRIVEFISH_ENABLE_FUSE=yes` and install the matching FUSE runtime on the phone. Set `DRIVEFISH_FUSE_API=2` or `3` when the phone requires that version.
