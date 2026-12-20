# Validation: 0.0.1.2

18 host source/tooling tests and shell syntax checks pass, including the new
static recovery guard assertions and a mocked publication test using actual
local Git remote registration and cleanup on push success and failure.
The patch was reconstructed against the original 0.0.1 archive plus the
0.0.1.1 patch and checked for clean applicability. No live GitHub operations,
Qt target compilation, SDK linking, or phone tests were performed here.
NordPassFish's supplied validation record is a reference for the tested
foreground storage pattern, not evidence that MegaFish passes on device.
The boot-marker recovery pattern is new in NordPassFish 0.0.8 and still
unverified there. Do not use real credentials. Earlier builder signature
warnings and lock-enforcement gates remain outstanding.

---

# Validation: 0.0.1.1

The previous 0.0.1 source compiled and linked with Qt 5.6.3 and Sailfish Secrets in the 5.2.0.15 AArch64 Docker builder. The developer installed the private prerelease and reported immediate service code 43 on create and remove, despite successful plugin discovery, and a timeout on the MEGA website check. These are device failures, not passed security gates. The builder logged package signature NOKEY warnings, which remain an open trust-configuration issue.

The 0.0.1.1 update passes 16 host source/tooling tests and Bash syntax checks. The patch has been checked against the original 0.0.1 source archive. The new C++ changes, Docker packaging and SDK probe have not been executed against the actual target here. No new RPM has been built or uploaded. The symbolic meaning of code 43 must be established against the device/target enum, not inferred from the number. The explicit SQLCipher selection is a diagnostic correction to test, not a confirmed resolution. Device-lock enforcement remains unverified. No real credentials should be used yet.

## 2026-12-11: SDK native build and device metadata

Developer reported all three source archive SHA-256 checks passed; Crypto++ upstream validation passed; libsodium 101/101 passed; ICU native preflight passed. Corrected header precedence and explicit zlib linkage allowed SDK v10.22.0 to compile, link and execute the offline handle round trip inside builder image `sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008`. Output probe SHA-256 `e99bc4d7371b156d9514b713b34d60f37a97c050af8c68129045f6e44a8aef6a`. Runtime linkage to system SQLite, curl, ICU 73, OpenSSL 3, zlib, standard runtimes; no dynamic Crypto++/sodium/libuv/SDK library. On actual Jolla Sailfish OS 5.2.0.22, 52/52 required RPM capabilities matched with identical provider versions. Metadata only; not SDK execution on device. Cached RPM signature audit inconclusive (no cached candidate RPMs).

0.0.2 app/RPM and device probe remain pending. No real credentials or SDK API sessions.

The 0.0.2 patch was tested against a reconstructed 0.0.1.2 baseline; host tests exercise source invariants, synthetic ELF and licence archive staging, wrong hash/architecture/builder/dirty-checkout rejection, and publication/provenance guards. This does not compile Qt or package the actual developer-built binary.


## 0.0.2 device report and 0.0.2.1 scope

Developer reported the packaged offline handle probe running as an app child, Qt MEGA endpoint HTTP 200 and two successful encrypted public-fixture round trips. Device lock enforcement and actual SDK API initialisation/networking remain unverified. The next worker and observer are diagnostics only; see RELEASE-0.0.2.1.md.
