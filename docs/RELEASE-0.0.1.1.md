MegaFish 0.0.1.1 — private diagnostic development prerelease.

- Report symbolic Secrets error names, plugin names, versions and status flags.
- Test the advertised platform SQLCipher plugin by explicit name while retaining owner-only/device-lock/relock semantics. Refuse unknown backends.
- Compare public MEGA and Sailfish HTTPS endpoints; report Qt TLS versions, handshake and response status.
- Use existing local 5.2.0.15 AArch64 Docker builder; support private test prereleases via Harpoon.
- Add RPM changelog and wrap package description.

No MEGA SDK is linked in the app. No account access or real session storage is implemented. AArch64 build and device retest required. A passing sample round trip alone does not establish locked-device enforcement.
