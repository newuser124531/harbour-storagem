MegaFish 0.0.1.2 — private diagnostic development prerelease.

The 0.0.1.1 device report confirmed plugin discovery, InvalidCollectionError
(43) at create/delete, a successful MEGA TLS handshake followed by a timeout,
and an HTTP 200 response from Sailfish. No storage round trip was established.

This revision adapts the GUI request pattern and recovery design from the
user-provided NordPassFish tree at 3a8a59b9682bc781bbc903f0cc25ac3122a8b762
(src/gui_auth_lab.cpp, docs/STORAGE-LAB.md, docs/GUI-AUTH-LAB.md and
 docs/VALIDATION.md). NordPassFish's 0.0.2 alphanumeric collection and
0.0.5.1 foreground GUI cycle passed on the development phone. Its 0.0.8
persistent in-flight boot marker is not yet device-validated. The likely cause
of the MegaFish create failure is the old hyphenated collection name, but
this is not independently confirmed by the target daemon source or a retest.

- Generate a fresh UUID, then derive a 31-character alphanumeric MGF-prefixed
  collection identifier; only the synthetic MegaFish namespace is accessible.
- Discover SQLCipher; request OwnerOnlyMode, DeviceLockRelock and
  SystemInteraction, with separate explicit foreground create/store/read/delete.
- Persist only the public fixture identifier and boot marker in app-private
  settings. Refuse storage if journal access or boot identity fails. Hold a
  process lock and never treat a watchdog as daemon cancellation. Require a
  phone reboot before cleanup when the previous request outcome is uncertain.
- Keep exact-fixture cleanup separate from successful round-trip claims. Do not
  touch any NordPassFish collections or earlier MegaFish diagnostic identifiers.
- Fix Git temporary remote registration; require the intended GitHub account,
  verified private repository and clean main; retain provenance checks.
- Do not change the website tests or introduce real credentials.

The lock observer and separate-UID experiments remain reference work, not
integrated functionality. The MEGA SDK is still a separate compile/link probe.
