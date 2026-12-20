# MegaFish 0.19.1

Private preview for disposable MEGA accounts.

MegaFish 0.19.0 could include FUSE based on the libraries in the builder. This made the RPM require the corresponding runtime on the phone, even when the Cloud Drive mount was unused. The standard 0.19.1 build produces an RPM without FUSE dependencies and checks its requirements before staging it for installation.

Build a clean checkout with `bash tools/ci-build.sh --local`. Use `devel-su rpm -Uvh` to upgrade on the phone. After installation, open MegaFish from the launcher, reconnect the saved account and run through the [0.19.0 device checks](RELEASE-0.19.0.md).

For the optional read-only Cloud Drive mount, build a separate checkout with `MEGAFISH_ENABLE_FUSE=yes bash tools/ci-build.sh --local`. That candidate needs the matching FUSE runtime and user access to `/dev/fuse` on the phone. The [mount instructions](RELEASE-0.19.0.md#read-only-mount) describe how to connect.
