# Architecture

## Process and data ownership

The Sailfish Silica interface talks to `LiveAccount` on Qt's event loop. The controller owns the selected account, browser state, and operation deadlines. The native SDK worker performs MEGA requests over a bounded command pipe. Media and image decoding run in their own helpers under the app's Sailjail permissions.

Sailfish Secrets holds the remembered session and offline key for each account. A boot-aware journal records unfinished credential operations. The encrypted vault holds offline files, transfer checkpoints, and sync rules. Explicit exports and local mirrors use ordinary files under the destination's permissions.

The foreground app and the full build’s background sync service use `/usr/bin/harbour-storagem` and share the `io.github.newuser124531.StorageM` Sailjail and Qt identity. Storage M has its own Secrets collections and vault. The foreground app owns the matching D-Bus service. Subsequent launcher and link invocations forward to that process. Sailfish shares files to `/share/upload` and links to `/share/importlink`. Both routes show a review before writing to MEGA.

## Transfers and sync

The controller sends a command, records the expected reply, and starts its deadline. The worker stages transfer data privately and reports numeric progress. The controller validates the result before publishing a downloaded file. The upload queue keeps protected checkpoints and waits for a confirmed destination after an uncertain cloud write.

Local filesystem changes and worker-reported remote changes schedule eligible sync pairs. The scheduler coalesces bursts of changes and checks permissions, network policy, and account ownership before it starts a pair. Where both sides have changed, the sync engine records a conflict for review.

The Sailfish user service and timer can run eligible sync while the app is closed. The phone must be awake and Sailfish Secrets must be able to supply the saved credential without a device prompt.

## Source map

| Area | Entry point |
| --- | --- |
| App start, background service, and link activation | [main.cpp](../src/main.cpp) |
| Account, browser, and operation state | [liveaccount.h](../src/liveaccount.h) and [livebrowser.inc](../src/livebrowser.inc) |
| Sync, retry, and transfer checkpoints | [foldersync.inc](../src/foldersync.inc) and [transferqueue.inc](../src/transferqueue.inc) |
| Worker transport and command handling | [command_pipe.h](../sdk/worker/command_pipe.h) and [protocol.h](../sdk/worker/protocol.h) |
| Offline data format and recovery | [Vault format](VAULT-FORMAT.md) and [rememberedsession.cpp](../src/rememberedsession.cpp) |

[Privacy](../PRIVACY.md) · [Security](../SECURITY.md) · [Dependencies](DEPENDENCIES.md)
