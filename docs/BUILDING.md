# Building

Use the existing ARM64 Sailfish builder image `ghcr.io/sailfishos-open/docker-sailfishos-builder-aarch64:5.2.0.15` and a clean Git checkout on the Mac.

```bash
bash tools/ci-build.sh --local
```

The build checks the local image ID and uses `--rm --pull=never --platform linux/arm64`. It installs dependencies inside disposable containers, verifies the pinned archives, and compiles the SDK and image codecs offline. It stages the completed and verified release in `dist/ci-release` and writes the platform package and signing report to `dist/platform-security.txt`. [Platform evidence](../SECURITY.md#sailfish-platform-evidence)

Keep `dist/ci-release` with its checkout so you can retry an interrupted upload without rebuilding. Move that directory aside before building a replacement. If a process was forcibly stopped, remove the empty `dist/.native-build.lock` directory after confirming the build has stopped.

Run `bash tools/test.sh` for host checks and `python3 tools/check-translations.py --require-all` for translation coverage. The RPM build also checks QML, the worker protocol, Office readers, and the vault. Use the release checklist on a Jolla to record device results for the installed version. [Release checklist](RELEASE-CHECKLIST.md)

The standard RPM has no FUSE runtime dependency. To build the optional read-only mount, set `DRIVEFISH_ENABLE_FUSE=yes` and install the matching FUSE runtime on the phone. Set `DRIVEFISH_FUSE_API=2` or `3` when the phone requires that version.

For a local Store candidate, run `bash tools/ci-build.sh --local --harbour`. The candidate and its corresponding source are staged in `dist/harbour-candidate`. It has its own numeric RPM release suffix. Run `bash tools/check-harbour-rpm.sh` for local validation with Jolla’s pinned validator and the same image. A failure leaves the RPM and a log in `dist` for diagnosis.

[Publishing the RPM](CI-RELEASES.md) · [Dependency sources and notices](DEPENDENCIES.md)
