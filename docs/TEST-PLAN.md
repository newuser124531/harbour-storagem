# Acceptance report — 0.0.2

Host checks are not target compilation or device validation. Record results explicitly.

| Gate | Expected | Result |
|---|---|---|
| Pinned SDK/dependencies | Official full commit, archive SHA-256 matches, native dependency tests | Developer reported pass, 2026-12-11 |
| SDK compile/link/execute in builder | AArch64 executable, offline public API round trip | Developer reported pass |
| Device ABI inventory | All 52 runtime RPM capabilities present | Developer reported pass on Sailfish OS 5.2.0.22 (metadata only) |
| RPM build | Staged artifact hash, source commit, private RPM checksum and SDK provenance | Pending |
| Install/launch | Native app starts under Sailjail | Pending |
| Native SDK test | Fixed helper exits normally and returns expected public test output | Pending |
| Native SDK offline repeat | Same result without network | Pending |
| Qt public endpoint | HTTPS response, no account or SDK command; bounded offline error | Pending |
| Storage regression | Public fixture create/store/read/compare/remove | 0.0.1.2 passed; 0.0.2 pending |
| Storage recovery | Unknown operation blocked on current boot, reboot and exact-fixture cleanup | Pending |
| Physical lock | Actual lock enforcement and session lifecycle | Pending |
| Supply chain | RPM/upstream signatures, builder provenance, vulnerability and licence review | Inconclusive; no cached candidate RPMs |
| Full SDK initialisation and TLS | Legitimate app key, unauthenticated SDK connection | Pending |
| Account access | Not implemented; do not test credentials | Blocked |

If storage fails, retain the safe report and follow the recovery state. Do not retry unknown requests or weaken permissions. If native helper execution fails, report the app diagnostic; do not disable Sailjail. Private prerelease only. See `docs/RELEASE-0.0.2.md`.


## 0.0.2.1 acceptance

See [RELEASE-0.0.2.1.md](RELEASE-0.0.2.1.md) for exact acceptance instructions. Treat successful SDK construction, successful public request callback, fixture round trip and independently observed lock denial as distinct tests.
