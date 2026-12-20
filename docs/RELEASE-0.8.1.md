# MegaFish 0.8.1 — startup repair

This corrects invalid QML object separators in the 0.8.0 cloud header, which could prevent the sign-in page from loading. The RPM build now checks every installed QML file using the target Qt 5.6.3 parser. Sign-in is independent of workspace loading, with a visible error if either interface cannot be loaded. The optional `--check-qml` argument checks component imports and types on the device without signing into MEGA.

Upgrade through Harpoon and reopen MegaFish. Confirm that the sign-in form is visible, then check the previously introduced password-manager switching and screen-lock behaviour. Continue using disposable accounts. The 0.8.0 feature and security limits remain; syntax validation does not establish full device acceptance.
