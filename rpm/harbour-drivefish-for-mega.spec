Name: harbour-drivefish-for-mega
# The launcher, executable and resource paths identify existing Secrets collections.
%global app_identity harbour-megafish
%global __provides_exclude_from ^/usr/libexec/harbour-megafish/image-codecs/.*$
# These exact shared libraries ship beside the preview executable.
%global __requires_exclude ^lib(de265[.]so[.]0|heif[.]so[.]1|raw_r[.]so[.][0-9]+)([(]|$)
Version: 0.38.0
Release: 1
Summary: DriveFish for MEGA, a native cloud drive for Sailfish OS
Group: Qt/Qt
License: GPL-3.0-only AND BSD-2-Clause AND BSD-3-Clause AND BSL-1.0 AND ISC AND MIT AND LGPL-3.0-or-later AND LGPL-2.1-only AND CC-BY-3.0
Source0: %{name}-%{version}.tar.bz2
URL: https://github.com/newuser124531/drivefish-for-mega
Provides: harbour-megafish = %{version}-%{release}
Obsoletes: harbour-megafish < %{version}
Requires: sailfishsilica-qt5
Requires: sailfishsecretsdaemon-secretsplugins-default
Requires: qt5-qtmultimedia-plugin-mediaservice-gstmediaplayer
BuildRequires: pkgconfig(sailfishapp)
BuildRequires: pkgconfig(sailfishsecrets)
BuildRequires: pkgconfig(gstreamer-1.0) >= 1.10
BuildRequires: pkgconfig(gstreamer-app-1.0)
BuildRequires: pkgconfig(gstreamer-video-1.0)
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(zlib)
BuildRequires: pkgconfig(Qt5Gui)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Network)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: qt5-qttools-linguist

%description
Native cloud workspace with file search, photo browsing, folder access,
public links, batch file actions and transfer queues. Includes protected
sign-in, encrypted offline copies, two-way folder sync and camera backup.
Supports saved accounts, File Requests and scheduled unattended sync.
Private release candidate for device qualification.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5
make %{?_smp_mflags}
linguist="$(qmake -qt=5 -query QT_HOST_BINS)/lrelease"
for catalogue in translations/harbour-megafish_*.ts; do
    "$linguist" -nounfinished "$catalogue" -qm "${catalogue%.ts}.qm"
done
c++ -std=c++17 -O2 -fPIE -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wall -Wextra -Werror -pie -Wl,-z,relro,-z,now,-z,noexecstack sdk-probe/auth-next/demo_worker.cpp -o megafish-demo-worker
c++ -std=c++11 -O2 -fPIC -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wall -Wextra \
    -pie -Wl,-z,relro,-z,now,-z,noexecstack \
    $(pkg-config --cflags Qt5Core gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
    src/mediaworker.cpp $(pkg-config --libs Qt5Core gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
    -o megafish-media-worker

%check
# Reject malformed QML from the actual RPM staging tree before publication.
bash tools/check-qml.sh %{buildroot}%{_datadir}/%{app_identity}/qml
# Execute the same protocol on ARM64, without ever enabling a real login.
c++ -std=c++17 -O2 -Wall -Wextra -Werror -DMEGAFISH_HOST_TEST sdk-probe/auth-next/demo_worker.cpp -o megafish-demo-test
[ "$(printf 'BEGIN\nMFA\nCONFIRM\nSUSPEND\n' | ./megafish-demo-test --demo-session)" = "$(printf 'READY\nMFA\nTOKEN MGF-DEMO-SESSION-V003\nACTIVE\nSUSPENDED\n')" ]
[ "$(printf 'RESTORE MGF-DEMO-SESSION-V003\nREVOKE\n' | ./megafish-demo-test --demo-session)" = "$(printf 'READY\nACTIVE\nREVOKED\n')" ]
if printf 'LOGIN actual\n' | ./megafish-demo-test --demo-session; then exit 1; fi
[ "$(printf 'RESTORE MGF-DEMO-SESSION-V003\nLIST ROOT 0\nREVOKE\n' | ./megafish-demo-test --demo-session | grep -c '^END$')" = 1 ]
if printf 'LIST ROOT 0\n' | ./megafish-demo-test --demo-session; then exit 1; fi
c++ -std=c++11 -O2 -Wall -Wextra -Werror tests/drive_reply_test.cpp -o megafish-drive-test
./megafish-drive-test
c++ -std=c++17 -O2 -Wall -Wextra -Werror sdk-probe/live-next/protocol_test.cpp -o megafish-live-test
./megafish-live-test
c++ -std=c++17 -O2 -Wall -Wextra -Werror tests/session_export_test.cpp -o megafish-session-export-test
./megafish-session-export-test
# Treat the SDK's Qt 5.6 headers as system headers while checking MegaFish with -Werror.
qt_cflags="$(pkg-config --cflags Qt5Core)"
qt_cflags="$(printf '%s\n' "$qt_cflags" | sed -E 's/(^|[[:space:]])-I/\1-isystem /g')"
c++ -std=c++11 -fPIC -O2 -Wall -Wextra -Werror $qt_cflags -Isdk-artifacts/vault-crypto/include \
    tests/offline_vault_test.cpp src/offlinevault.cpp sdk-artifacts/vault-crypto/libsodium.a \
    $(pkg-config --libs Qt5Core) -pthread -o megafish-offline-test
./megafish-offline-test
c++ -std=c++11 -fPIC -O2 -Wall -Wextra -Werror $qt_cflags \
    tests/office_reader_test.cpp src/officereader.cpp $(pkg-config --libs Qt5Core zlib) -o megafish-office-test
./megafish-office-test
rm -f megafish-office-test megafish-offline-test
rm -f megafish-session-export-test
rm -f megafish-demo-test megafish-drive-test megafish-live-test

%install
%qmake5_install
printf '%%s\n' '%{name} %{version}-%{release}' > %{buildroot}%{_datadir}/%{app_identity}/build-version
install -D -m 0755 megafish-media-worker %{buildroot}/usr/libexec/harbour-megafish/megafish-media-worker
install -d %{buildroot}%{_datadir}/%{app_identity}/translations
install -m 0644 translations/languages.json translations/harbour-megafish_*.qm %{buildroot}%{_datadir}/%{app_identity}/translations/
# Private native helpers inherit the launching process’s permissions.
install -D -m 0755 sdk-artifacts/megafish-sdk-probe %{buildroot}/usr/libexec/harbour-megafish/megafish-sdk-probe
install -D -m 0755 sdk-artifacts/megafish-live-worker %{buildroot}/usr/libexec/harbour-megafish/megafish-live-worker
if [ -x sdk-artifacts/image-codecs/megafish-preview ]; then
    install -d %{buildroot}/usr/libexec/harbour-megafish/image-codecs
    install -m 0755 sdk-artifacts/image-codecs/* %{buildroot}/usr/libexec/harbour-megafish/image-codecs/
fi
install -D -m 0755 megafish-demo-worker %{buildroot}/usr/libexec/harbour-megafish/megafish-demo-worker
install -D -m 0644 rpm/harbour-megafish-sync.desktop %{buildroot}%{_datadir}/applications/harbour-megafish-sync.desktop
for unit in service timer; do
    install -D -m 0644 rpm/systemd/harbour-megafish-sync.$unit %{buildroot}%{_prefix}/lib/systemd/user/harbour-megafish-sync.$unit
done
mkdir -p %{buildroot}%{_prefix}/lib/systemd/user/timers.target.wants
ln -s ../harbour-megafish-sync.timer %{buildroot}%{_prefix}/lib/systemd/user/timers.target.wants/harbour-megafish-sync.timer
mkdir -p %{buildroot}%{_datadir}/%{app_identity}/sdk-notices
cp -a sdk-artifacts/notices/. %{buildroot}%{_datadir}/%{app_identity}/sdk-notices/
install -m 0644 sdk-artifacts/sdk-provenance.json %{buildroot}%{_datadir}/%{app_identity}/sdk-provenance.json
install -m 0644 THIRD_PARTY_NOTICES.md %{buildroot}%{_datadir}/%{app_identity}/THIRD_PARTY_NOTICES.md
install -m 0644 COPYRIGHT %{buildroot}%{_datadir}/%{app_identity}/COPYRIGHT

%files
%defattr(-,root,root,-)
%license LICENSE
%{_bindir}/%{app_identity}
/usr/libexec/harbour-megafish
%{_datadir}/%{app_identity}
%{_datadir}/applications/%{app_identity}.desktop
%{_datadir}/applications/harbour-megafish-sync.desktop
%{_prefix}/lib/systemd/user/harbour-megafish-sync.service
%{_prefix}/lib/systemd/user/harbour-megafish-sync.timer
%{_prefix}/lib/systemd/user/timers.target.wants/harbour-megafish-sync.timer
%{_datadir}/icons/hicolor/*/apps/%{app_identity}.png

%changelog
* Sun Dec 20 2026 DriveFish maintainers - 0.38.0-1
- Rename the package to harbour-drivefish-for-mega and replace the earlier RPM on upgrade.
- Preserve the launcher and secure-storage identity.
- Package the GPL-3.0 licence alongside the existing upstream notices.

* Sat Dec 19 2026 DriveFish maintainers - 0.37.0-1
- Add About with the app and package versions and runtime information.
- Copy a support report with recent secure storage outcomes from Settings.

* Sat Dec 19 2026 DriveFish maintainers - 0.36.0-1
- Preserve the offline vault key when signing out of MEGA.
- Allow authenticated vault recovery after restarting from an interrupted removal.
- Report secure-storage request failures and timeouts by operation.

* Sat Dec 19 2026 DriveFish maintainers - 0.35.0-1
- Display DriveFish for MEGA and install the Sailfish launcher icon.
- Keep the existing RPM, Sailjail, credential, and offline storage identity.
- Receive Browser links and retain share-to-upload and link import.

* Sat Dec 19 2026 MegaFish maintainers - 0.34.0-1
- Increase spacing, tap targets, text and icon size in the Drive and Offline action lists.
- Use TubeFish appearance sizing with Large icons as the default.
- Identify new MEGA sessions as MegaFish and attempt to close unsaved sessions on normal exit.

* Sat Dec 19 2026 MegaFish maintainers - 0.33.0-1
- Use native Medium and Small text for file rows and overflow actions.
- Isolate audio and video decoding from the main application.
- Log native typography and playback outcomes for device checks.

* Sat Dec 19 2026 MegaFish maintainers - 0.32.1-1
- Show cloud and offline overflow actions in one column.

* Sat Dec 19 2026 MegaFish maintainers - 0.32.0-1
- Move encrypted offline storage between the phone and an SD card.
- Wrap long source lines, add a native MP4 playback path and release private previews on close.

* Sat Dec 19 2026 MegaFish maintainers - 0.31.0-1
- Add companion-app sizing presets and compact direct item actions.
- Expand private previews and match offline open behavior to Drive.
- Add an offline storage slider with a free-space reserve.

* Sat Dec 19 2026 MegaFish maintainers - 0.30.0-1
- Follow the active Sailfish Ambience and add text, icon and spacing controls.
- Toggle item selection on press and hold in Drive list and grid views.

* Sat Dec 19 2026 MegaFish maintainers - 0.29.0-1
- Match the approved Quick Tabs prototype with the Fjord background and outline icons.
- Keep Drive shortcuts with either tab layout, and fix clipped section headings.

* Sat Dec 19 2026 MegaFish maintainers - 0.28.0-1
- Add Drive and Offline tabs with an optional Photos tab.
- Add context-specific menus and persistent batch selection controls.

* Fri Dec 18 2026 MegaFish maintainers - 0.27.0-1
- Redesign Drive, Places, offline browsing and transfers around Sailfish Silica.
- Group preferences and add a private activity summary to the cover.

* Fri Dec 18 2026 MegaFish maintainers - 0.26.0-1
- Package bounded HEIC and camera RAW previews using dedicated decoders.
- Retry uploads interrupted during local preparation without an uncertain write.
- Browse and refresh mirrors for selected Drive folders from the Files page.

* Fri Dec 18 2026 MegaFish maintainers - 0.25.0-1
- Keep separate checkpoints for parallel transfers and resume one-shot folder copies.
- Restore running queues after an interruption and reconcile uncertain uploads.
- Show Files paths for local mirrors and account-specific read-only mounts.

* Fri Dec 18 2026 MegaFish maintainers - 0.24.0-1
- Extend transfer checkpoints to eligible direct uploads and sync pairs.
- Verify interrupted queued uploads against the cloud before a retry.
- Open a Drive folder mirror from Files and watch sync pairs while the app is closed.

* Fri Dec 18 2026 MegaFish maintainers - 0.23.0-1
- Extend protected transfer reconnect and offline selection workflows.
- Add Sailfish file actions, subscription details and per-run sync activity.
- Package selectable Qt translation catalogues.

* Fri Dec 18 2026 MegaFish maintainers - 0.22.0-1
- Add continuous Drive scrolling with retained batch selections and more paste choices.
- Add native MEGA signup, key-based recovery, pricing and paged Device Centre.
- Compare sync conflicts privately and extend reconnect, history and notification coverage.

* Fri Dec 18 2026 MegaFish maintainers - 0.21.0-1
- Remove chat and calls from the app and native worker.
- Extend Drive navigation, sharing, account security and sync diagnostics.
- Add offline edit write-back and a Portuguese interface catalogue.

* Fri Dec 18 2026 MegaFish maintainers - 0.20.1-1
- Remove the Calligra viewer and open supported Office files in the built-in reader.
- Use the system Open with action for older Office formats.

* Fri Dec 18 2026 MegaFish maintainers - 0.20.0-1
- Read text and cell values in Office files without the optional Calligra component.
- Delete individual earlier versions and open MEGA meeting invitations.
- Keep FUSE disabled in standard packages.

* Fri Dec 18 2026 MegaFish maintainers - 0.19.1-1
- Build the standard package without the optional FUSE runtime dependency.
- Check the generated standard RPM's requirements before staging it.

* Thu Dec 17 2026 MegaFish maintainers - 0.19.0-1
- Keep encrypted queued upload checkpoints across application restarts.
- Stop File Requests created by another MEGA client.
- Add the native chat and meeting directory with a separate chat window.
- Provide a read-only Cloud Drive mount when built with FUSE.

* Thu Dec 17 2026 MegaFish maintainers - 0.18.0-1
- Run queued uploads and downloads in groups of up to three.
- Resume large queued downloads and save larger versions and sync files.
- Stream large offline copies directly into encrypted storage.
- List and edit active File Requests and receive MEGA links from Sailfish.

* Thu Dec 17 2026 MegaFish maintainers - 0.17.0-1
- Remember and switch between accounts with separate offline storage.
- Create, check, share and stop MEGA File Requests.
- List active MEGA sessions and revoke other sessions.
- Run opted-in scheduled sync while the screen is locked or the app is closed.

* Thu Dec 17 2026 MegaFish maintainers - 0.16.0-1
- Add large uploads and extend the transfer queue to 8 GiB per file.
- Resume large saved downloads and verify the completed file with MEGA's MetaMAC.
- Stream cloud audio and video in the app.
- Add transfer speed limits, local sync watching and camera backup while charging.
- Import individual items from a public folder preview.

* Thu Dec 17 2026 MegaFish maintainers - 0.15.0-1
- Add large saved downloads and pause or resume for active file transfers.
- Add cloud albums and public-link previews.
- Allow uploads, folder creation and renaming according to incoming-share access.
- Add contacts, contact invitations and account notifications.

* Thu Dec 17 2026 MegaFish maintainers - 0.14.0-1
- Add in-app document and media viewing through optional Sailfish components.
- Add paged scrolling, extended search, file metadata, Rubbish Bin actions and earlier-version downloads.
- Add folder transfers, encrypted transfer history, offline browsing, sync paths and camera backup options.
- Extend public-link import, expiry and password protection.

* Thu Dec 17 2026 MegaFish maintainers - 0.13.0-1
- Refine Drive, media previews, transfer controls and navigation for Sailfish Ambience.
- Add batch copy and move, outgoing shares, folder permissions and public-link management.
- Browse device folders and queue or upload files from multiple locations.

* Thu Dec 17 2026 MegaFish maintainers - 0.12.1-1
- Unlock encrypted offline copies independently of MEGA reconnect.

* Tue Dec 15 2026 MegaFish maintainers - 0.12.0-1
- Make saved sign-in reads retryable without removing encrypted offline data.
- Recover from expired sessions and refresh the protected credential in place.
* Tue Dec 15 2026 MegaFish maintainers - 0.11.0-1
- Store pending transfers in the encrypted vault and support files up to 256 MiB.
- Add upload-only sync, per-pair options and file conflict and deletion review.
- Add incoming shares, folder invitations, file-link import and version history.
- Save edited files to the vault and export encrypted offline folders.
* Tue Dec 15 2026 MegaFish maintainers - 0.10.2-1
- Open a destination picker for incoming shares and show the upload result.
* Tue Dec 15 2026 MegaFish maintainers - 0.10.1-1
- Activate MegaFish from Sailfish Share and accept shared plain text.
* Tue Dec 15 2026 MegaFish maintainers - 0.10.0-1
- Improve remembered sign-in controls and access to encrypted offline files.
- Add folder sync, camera backup, native sharing and media thumbnails.
* Tue Dec 15 2026 MegaFish maintainers - 0.9.1-1
- Use native Silica back gestures for folders, search and recent views.
- Prefer prompt-free remembered sign-in and reopen completed transfers.
- Add encrypted offline copies and download-only sync.
* Tue Dec 15 2026 MegaFish maintainers - 0.9.0-1
- Introduce notch-aware Home, Drive, Media and Menu navigation, account details and configurable appearance.
- Add explicit saved-session unlock, local suspension and recovery through Sailfish Secrets.
- Retain strict transport and bounded transfer staging.
* Tue Dec 15 2026 MegaFish maintainers - 0.8.1-1
- Fix QML object separator syntax that prevented startup.
- Parse all packaged QML with the target Qt 5.6 parser and isolate workspace loading.
- Provide a readable startup error and an optional device-side QML component check.
* Tue Dec 15 2026 MegaFish maintainers - 0.8.0-1
- Retain short in-memory sessions across ordinary app switching, observe screen lock and blanking.
- Add direct sign-in, neutral surfaces, icon navigation and file opening.
* Tue Dec 15 2026 MegaFish maintainers - 0.7.0-1
- Replace development landing and file workspace with direct sign-in, native list navigation, dialogs and settings.
- Add cross-folder cut/copy/paste and direct downloads from search and favourites.
* Mon Dec 14 2026 MegaFish maintainers - 0.6.0-1
- Improve file browsing and contextual actions.
- Add live transfer progress and increase the bounded transfer size to 64 MiB.
* Sun Dec 13 2026 MegaFish maintainers - 0.5.0-1
- Add scoped cloud views, sorting, copy and recoverable batch management.
- Streamline native navigation and build private releases in ARM64 CI.
* Sun Dec 13 2026 MegaFish maintainers - 0.0.4.2-1
- Add guarded cloud item rename, move and move to Rubbish Bin.
* Sun Dec 13 2026 MegaFish maintainers - 0.0.4.1-1
- Add bounded native uploads and explicit cloud-folder creation.
* Sun Dec 13 2026 MegaFish maintainers - 0.0.4-1
- Add bounded native MEGA downloads and no-overwrite local publication.
* Sun Dec 13 2026 MegaFish maintainers - 0.0.3.3-1
- Make MEGA account trial navigation independent of public demo recovery state.
- Preserve pending-operation and foreground guards; report worker startup failures.
* Sun Dec 13 2026 MegaFish maintainers - 0.0.3.2-1
- Add native disposable-account login, MFA, read-only browsing and logout.
- Keep real credentials and sessions outside persistent application storage.
* Sat Dec 12 2026 MegaFish maintainers - 0.0.3.1-1
- Stabilise account worker readiness and system authentication continuation.
- Add a bounded read-only demo drive and native MEGA drive adapter source.
* Sat Dec 12 2026 MegaFish maintainers - 0.0.3-1
- Native account preview with synthetic MFA, secure session persistence and background suspension.
- Package the previously device-qualified hardened SDK.
* Fri Dec 11 2026 MegaFish maintainers - 0.0.2.1-1
- Reuse SDK build objects for initialisation and unauthenticated request worker.
- Add non-interactive physical-lock observation of the public fixture.
* Fri Dec 11 2026 MegaFish maintainers - 0.0.2-1
- Package the verified local native SDK offline probe and add in-app execution.
- Test public API endpoint reachability without account data.
* Fri Dec 11 2026 MegaFish maintainers - 0.0.1.2-1
- Use uniquely named public fixture and explicit authenticated operations.
- Persist uncertain requests and fix private publication remote.
* Fri Dec 11 2026 MegaFish maintainers - 0.0.1.1-1
- Improve device security and connectivity diagnostics.
- Use Docker-based target build tooling.
