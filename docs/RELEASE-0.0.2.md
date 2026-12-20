# MegaFish 0.0.2 — native SDK device runtime qualification

Private, diagnostic-only milestone, based on the developer's successful build on 11 December 2026. No real account access; no new permissions; no additional dependencies should be required on the tested device. The 0.0.1.2 storage fixture remains unchanged, including recovery journal namespace.

## Build input

`third_party/sdk-probe-artifact.json` records the exact local AArch64 executable, source archive hashes, full SDK commit and image ID. `tools/build.sh` stages this exact input, collects available upstream licence/notice files, includes a manifest with the two zlib correction diffs and native RPM inventory hashes, and builds the application RPM via the established Docker builder. The release metadata identifies the SDK input hash; RPM stripping can alter the packaged bytes. The input executable was built from the developer's own pinned source in the retained container, not obtained from a binary mirror. The historical scripts in `tools/sdk-lab/` preserve how it was compiled. They are not required for this build and are not yet a production reproducible build system. A missing or altered artifact fails closed; do not substitute another binary or edit the pin simply to get a build.

## Manual acceptance

1. Build, install the private device-test prerelease with Harpoon and launch normally from the launcher. Do not use root or disable Sailjail. The native helper is packaged under `/usr/libexec/harbour-megafish/`; no independent desktop entry, daemon or setuid permissions.
2. Tap **Run native SDK test**. Expect `Native SDK: PASS (offline SDK handle conversion; executed as app child process).` Repeat with Wi-Fi/mobile data disabled. Report failure/timeout rather than weakening the sandbox.
3. Tap **Check MEGA API endpoint** online. HTTPS response code proves Qt endpoint reachability, not SDK connectivity, authentication or validity of any MEGA command. Compare with the Sailfish website control.
4. Confirm the existing public-fixture storage round trip still passes. No real credential; no reuse of a NordPassFish collection.
5. Copy report. Keep retained SDK container and outputs for subsequent SDK worker development.

## Gates and limitations

- The SDK and dependencies passed the developer's offline container build; the actual Jolla 5.2.0.22 matched all 52 ELF/RPM requirements in metadata. Execution inside Sailjail remains unverified until this release's test.
- The SDK helper contains only the already-tested handle conversion. No MegaApi instance, app key, SDK network call, account session or cloud access. Qt's direct public endpoint request is deliberately labelled separately.
- Child process separation avoids mixed TLS library versions; it is not a security boundary against same-user code.
- Source archive SHA-256 and local binary pin are integrity checks, not complete signature authentication. RPM signature audit remains inconclusive; cached RPMs unavailable. Review builder trust, package provenance, upstream signatures, dependencies, licences, SBOM, reproducibility and vulnerabilities before real credentials or distribution. No key imports, relaxed TLS checks or additional device permissions.
- Physical-lock behaviour, secure session lifetime, restart, logout and revocation remain unverified. No authentication UI or account secret storage until those gates pass and a legitimate SDK app key is available.
