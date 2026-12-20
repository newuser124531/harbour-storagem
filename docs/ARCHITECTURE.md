# Architecture

The Sailfish Silica interface talks to C++ controllers on the Qt event loop. DriveFish keeps MEGA operations in a separate native SDK worker. The worker uses a bounded command protocol and inherits the application’s Sailjail permissions. Separate helpers decode media and supported images.

Sailfish Secrets holds each remembered account’s session and offline key. Settings and a boot-aware recovery journal record the selected profile and unfinished credential operations. The vault holds protected offline files, transfer state and sync rules. Public links and explicit exports cross the app’s storage boundary only through the associated user actions.

Unattended sync uses a Sailfish user service and timer. It can work when the phone is awake and the platform supplies the saved credential, subject to the selected sync rules. Hardware suspend, network availability and platform authentication affect when work runs.

The new RPM name is `harbour-drivefish-for-mega`. The executable, desktop entry, Qt organisation and application identifiers, D-Bus identity and systemd unit names remain stable. In particular, Sailfish Secrets can identify an application using its executable path, so changing the filesystem name is distinct from changing the RPM name.

[Privacy](../PRIVACY.md) · [Security](../SECURITY.md) · [Dependencies](DEPENDENCIES.md)
