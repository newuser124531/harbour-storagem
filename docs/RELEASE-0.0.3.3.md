# MegaFish 0.0.3.3 — account trial navigation correction

This maintenance release separates the disposable MEGA trial from the synthetic account workflow. The previous version disabled the trial entry whenever the public demo could not begin a new sign-in, including when a demo session was saved or recovery was blocked.

## Changes

- Open **MEGA account trial** from the landing page or pull-down menu, regardless of demo journal state.
- Acknowledge the disposable-account restriction and select **Start account trial**. Outstanding demo requests and deferred operations must finish before the live worker starts. An idle demo worker is suspended; the saved collection and recovery journal are unchanged.
- Report specific startup failures without displaying credentials or raw SDK output. Foreground, non-root, process hardening and RAM-only cache guards remain mandatory.

## Build and validation

Reuse the existing 0.0.3.2 live-worker artifact pin and qualified SDK. Build only the application RPM with `tools/build.sh`; publish via `tools/publish-private.sh --device-test`. Do not rebuild or repin the SDK for this change.

Device acceptance: launch normally; select MEGA account trial from either entry with a signed-out or saved public demo. Enable the acknowledgement switch and start the worker. Complete the live acceptance procedure in [0.0.3.2](RELEASE-0.0.3.2.md). If startup fails, copy only the fixed trial report. A blocked demo journal remains subject to its original recovery rules; the trial does not remove or modify any demo collection.

Real session persistence and production-account use remain disabled. No additional permissions are requested. The native GUI trial and independent provenance remain unqualified.
