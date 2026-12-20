# Building

Use the existing ARM64 Sailfish builder image `ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64:5.2.0.15` and a clean Git checkout on the Mac.

```bash
bash tools/ci-build.sh --local
```

The script verifies the installed image ID, uses `--pull=never` and installs native build dependencies inside disposable containers. It verifies the pinned source archives and stages the RPM, checksums, corresponding source and build information in `dist/ci-release`. Keep that directory with its checkout to publish the build later.

Run `bash tools/test.sh` for host checks and `python3 tools/check-translations.py --require-all` for translation coverage. The RPM build also checks QML, the worker protocol, office readers and the vault. Follow the device checklist on a Jolla for the installed build. [Release checklist](RELEASE-CHECKLIST.md)

The standard RPM has no FUSE runtime dependency. To build the optional read-only mount, set `DRIVEFISH_ENABLE_FUSE=yes` and install the matching FUSE runtime on the phone. Set `DRIVEFISH_FUSE_API=2` or `3` when the phone requires that version.

[Publishing the RPM](CI-RELEASES.md) · [Dependency sources and notices](DEPENDENCIES.md)
