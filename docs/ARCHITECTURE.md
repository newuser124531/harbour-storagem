# Architecture

The Sailfish Silica interface talks to C++ controllers on the Qt event loop. DriveFish keeps MEGA operations in a separate native SDK worker. The worker uses a bounded command protocol and inherits the application’s Sailjail permissions. Separate helpers decode media and supported images.

Sailfish Secrets holds each remembered account’s session and offline key. Settings and a boot-aware recovery journal record the selected profile and unfinished credential operations. The vault holds protected offline files, transfer state and sync rules. Public links and explicit exports cross the app’s storage boundary only through the associated user actions.

Unattended sync uses a Sailfish user service and timer. It can work when the phone is awake and the platform supplies the saved credential, subject to the selected sync rules. Hardware suspend, network availability and platform authentication affect when work runs.

DriveFish installs under `harbour-drivefish-for-mega` with the Sailjail and session-bus identity `org.drivefish.DriveFishForMega`. The Qt identity scopes the configuration and internal vault, and the SD-card vault and Secrets collections are scoped to DriveFish. The foreground app and background sync share this identity. Sailfish sends shared uploads to `/share/upload` and shared links to `/share/importlink` on the session service. Link chooser launches use the same executable.

[Privacy](../PRIVACY.md) · [Security](../SECURITY.md) · [Dependencies](DEPENDENCIES.md)
