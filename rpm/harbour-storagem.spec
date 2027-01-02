Name: harbour-storagem
# The Store candidate uses public APIs and the Harbour installation layout.
%if 0%{?storagem_store}
%global store_suffix .1
%endif
%global app_identity %{name}
%global __provides_exclude_from ^/usr/share/harbour-storagem/lib/.*$
# LibRaw ships beside the preview executable.
%global __requires_exclude ^libraw_r[.]so[.][0-9]+([(]|$)
Version: 1.0.11
Release: 1%{?store_suffix}
Summary: An unofficial Sailfish OS client for MEGA cloud storage
Group: Qt/Qt
%if 0%{?storagem_store}
License: GPL-3.0-only AND BSD-2-Clause AND BSD-3-Clause AND BSL-1.0 AND ISC AND MIT AND LGPL-2.1-only AND CC-BY-3.0 AND Unicode-3.0 AND AGPL-3.0-or-later AND Apache-2.0 AND FTL AND OFL-1.1 AND IJG
%else
License: GPL-3.0-only AND BSD-2-Clause AND BSD-3-Clause AND BSL-1.0 AND ISC AND MIT AND LGPL-2.1-only AND CC-BY-3.0
%endif
Source0: %{name}-%{version}.tar.bz2
URL: https://github.com/newuser124531/harbour-storagem
Requires: sailfishsilica-qt5
Requires: sailfishsecretsdaemon-secretsplugins-default
%if 0%{?storagem_store}
Requires: qt5-qtdeclarative-import-multimedia
Requires: qt5-plugin-imageformat-jpeg
BuildRequires: qt5-plugin-imageformat-jpeg
%else
Requires: declarative-transferengine-qt5
Requires: qt5-qtmultimedia-plugin-mediaservice-gstmediaplayer
%endif
BuildRequires: pkgconfig(sailfishapp)
BuildRequires: pkgconfig(sailfishsecrets)
%if !0%{?storagem_store}
BuildRequires: pkgconfig(gstreamer-1.0) >= 1.10
BuildRequires: pkgconfig(gstreamer-app-1.0)
BuildRequires: pkgconfig(gstreamer-video-1.0)
%endif
BuildRequires: pkgconfig(Qt5Core)
BuildRequires: pkgconfig(Qt5Concurrent)
BuildRequires: pkgconfig(zlib)
BuildRequires: pkgconfig(sqlite3)
BuildRequires: pkgconfig(Qt5Gui)
BuildRequires: pkgconfig(Qt5Quick)
BuildRequires: pkgconfig(Qt5Qml)
BuildRequires: pkgconfig(Qt5Network)
BuildRequires: pkgconfig(Qt5DBus)
BuildRequires: qt5-qttools-linguist

%description
An unofficial Sailfish OS client for MEGA cloud storage. Browse photos and folders, search
files, manage public links, and run batch actions. Supports transfer
queues, saved accounts, protected sign-in, encrypted offline copies,
two-way folder sync, camera backup, File Requests, and scheduled sync.

%prep
%setup -q -n %{name}-%{version}

%build
%if 0%{?storagem_store}
%qmake5 CONFIG+=storagem_store
%else
%qmake5
%endif
make %{?_smp_mflags}
linguist="$(qmake -qt=5 -query QT_HOST_BINS)/lrelease"
for catalogue in translations/harbour-storagem_*.ts; do
    "$linguist" -nounfinished "$catalogue" -qm "${catalogue%.ts}.qm"
done
%if !0%{?storagem_store}
c++ -std=c++11 -O2 -fPIC -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wall -Wextra \
    -pie -Wl,-z,relro,-z,now,-z,noexecstack \
    $(pkg-config --cflags Qt5Core gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
    src/mediaworker.cpp $(pkg-config --libs Qt5Core gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
    -o drivefish-media-worker
%endif

%check
# Reject malformed QML from the actual RPM staging tree before publication.
bash tools/check-qml.sh %{buildroot}%{_datadir}/%{app_identity}/qml
# Check native activation and Browser, URI-list and text payloads on target Qt.
qt_host_bins="$(qmake -qt=5 -query QT_HOST_BINS)"
"$qt_host_bins/moc" src/linkactivation.h -o moc_linkactivation_test.cpp
c++ -std=c++11 -fPIC -I. tests/link_activation_test.cpp moc_linkactivation_test.cpp \
    $(pkg-config --cflags --libs Qt5Core Qt5DBus) -o drivefish-link-test
./drivefish-link-test
rm -f drivefish-link-test moc_linkactivation_test.cpp
# Execute the same protocol on ARM64, without ever enabling a real login.
c++ -std=c++11 -O2 -Wall -Wextra -Werror tests/drive_reply_test.cpp -o drivefish-drive-test
./drivefish-drive-test
c++ -std=c++17 -O2 -Wall -Wextra -Werror sdk/worker/protocol_test.cpp -o drivefish-live-test
./drivefish-live-test
c++ -std=c++17 -O2 -Wall -Wextra -Werror tests/session_export_test.cpp -o drivefish-session-export-test
./drivefish-session-export-test
# Treat the SDK's Qt 5.6 headers as system headers while checking Newuser Storage M with -Werror.
qt_cflags="$(pkg-config --cflags Qt5Core)"
qt_cflags="$(printf '%s\n' "$qt_cflags" | sed -E 's/(^|[[:space:]])-I/\1-isystem /g')"
c++ -std=c++11 -fPIC -O2 -Wall -Wextra -Werror $qt_cflags -Isdk-artifacts/vault-crypto/include \
    tests/offline_vault_test.cpp src/offlinevault.cpp sdk-artifacts/vault-crypto/libsodium.a \
    $(pkg-config --libs Qt5Core sqlite3) -pthread -o drivefish-offline-test
./drivefish-offline-test
c++ -std=c++11 -fPIC -O2 -Wall -Wextra -Werror $qt_cflags \
    tests/office_reader_test.cpp src/officereader.cpp $(pkg-config --libs Qt5Core zlib) -o drivefish-office-test
./drivefish-office-test
%if 0%{?storagem_store}
# Reject collisions with Qt codec and font plugins in the installed executable.
symbols="$(nm -D --defined-only --format=just-symbols %{buildroot}%{_bindir}/%{name})"
if printf '%s\n' "$symbols" | grep -Eq '^(fz_|pdf_|jpeg_|jinit_|jsimd_|FT_|hb_|cms[A-Z]|opj_|jbig2_|inflate|deflate|crc32|adler32|zlibVersion)'; then
    echo 'The application exports private PDF, image or font symbols.' >&2
    exit 1
fi
"$qt_host_bins/moc" src/pdfpreview.h -o moc_pdfpreview_test.cpp
c++ -std=c++11 -fPIC -O2 -Isdk-artifacts/pdf-reader/include \
    $(pkg-config --cflags Qt5Quick Qt5Concurrent) \
    tests/pdf_preview_test.cpp src/pdfpreview.cpp moc_pdfpreview_test.cpp \
    sdk-artifacts/pdf-reader/libmupdf.a sdk-artifacts/pdf-reader/libmupdf-third.a \
    -Wl,--gc-sections -Wl,--exclude-libs,libmupdf.a:libmupdf-third.a \
    $(pkg-config --libs Qt5Quick Qt5Concurrent) -lm -pthread -o drivefish-pdf-test
./drivefish-pdf-test
rm -f drivefish-pdf-test moc_pdfpreview_test.cpp
%endif
rm -f drivefish-office-test drivefish-offline-test
rm -f drivefish-session-export-test
rm -f drivefish-drive-test drivefish-live-test

%install
%qmake5_install
%if 0%{?storagem_store}
sed -i 's/;StorageMSecurityCode$//' %{buildroot}%{_datadir}/applications/%{name}.desktop
sed -i '/^\[Desktop Entry\]$/a X-Nemo-Application-Type=silica-qt5' %{buildroot}%{_datadir}/applications/%{name}.desktop
for viewer in GalleryViewport GalleryPhotoEditor PdfViewport IsolatedPlayback; do
    rm "%{buildroot}%{_datadir}/%{name}/qml/viewers/$viewer.qml"
done
%else
install -D -m 0644 rpm/StorageMSecurityCode.permission %{buildroot}%{_sysconfdir}/sailjail/permissions/StorageMSecurityCode.permission
install -D -m 0755 drivefish-media-worker %{buildroot}/usr/share/harbour-storagem/libexec/drivefish-media-worker
for viewer in QtPlayback PhotoEditor BundledPdfViewport; do
    rm "%{buildroot}%{_datadir}/%{name}/qml/viewers/$viewer.qml"
done
%endif
printf '%%s\n' '%{name} %{version}-%{release}' > %{buildroot}%{_datadir}/%{app_identity}/build-version
install -d %{buildroot}%{_datadir}/%{app_identity}/translations
install -m 0644 translations/languages.json translations/harbour-storagem_*.qm %{buildroot}%{_datadir}/%{app_identity}/translations/
# Private native helpers inherit the launching process’s permissions.
install -D -m 0755 sdk-artifacts/drivefish-live-worker %{buildroot}/usr/share/harbour-storagem/libexec/drivefish-live-worker
install -D -m 0755 sdk-artifacts/image-codecs/drivefish-preview %{buildroot}%{_datadir}/%{name}/libexec/drivefish-preview
install -d %{buildroot}%{_datadir}/%{name}/lib
install -m 0644 sdk-artifacts/image-codecs/libraw_r.so.* %{buildroot}%{_datadir}/%{name}/lib/
%if !0%{?storagem_store}
install -D -m 0644 rpm/harbour-storagem-sync.desktop %{buildroot}%{_datadir}/applications/harbour-storagem-sync.desktop
for unit in service timer; do
    install -D -m 0644 rpm/systemd/harbour-storagem-sync.$unit %{buildroot}%{_prefix}/lib/systemd/user/harbour-storagem-sync.$unit
done
mkdir -p %{buildroot}%{_prefix}/lib/systemd/user/timers.target.wants
ln -s ../harbour-storagem-sync.timer %{buildroot}%{_prefix}/lib/systemd/user/timers.target.wants/harbour-storagem-sync.timer
%endif
mkdir -p %{buildroot}%{_datadir}/%{app_identity}/sdk-notices
cp -a sdk-artifacts/notices/. %{buildroot}%{_datadir}/%{app_identity}/sdk-notices/
install -m 0644 sdk-artifacts/sdk-provenance.json %{buildroot}%{_datadir}/%{app_identity}/sdk-provenance.json
install -m 0644 THIRD_PARTY_NOTICES.md %{buildroot}%{_datadir}/%{app_identity}/THIRD_PARTY_NOTICES.md
install -m 0644 COPYRIGHT %{buildroot}%{_datadir}/%{app_identity}/COPYRIGHT
install -m 0644 LICENSE %{buildroot}%{_datadir}/%{app_identity}/LICENSE

%files
%defattr(-,root,root,-)
%if !0%{?storagem_store}
%license LICENSE third_party/MEGA-SDK-LICENSE
%endif
%{_bindir}/%{app_identity}
%{_datadir}/%{app_identity}
%{_datadir}/applications/%{app_identity}.desktop
%if !0%{?storagem_store}
%{_sysconfdir}/sailjail/permissions/StorageMSecurityCode.permission
%{_datadir}/applications/harbour-storagem-sync.desktop
%{_prefix}/lib/systemd/user/harbour-storagem-sync.service
%{_prefix}/lib/systemd/user/harbour-storagem-sync.timer
%{_prefix}/lib/systemd/user/timers.target.wants/harbour-storagem-sync.timer
%endif
%{_datadir}/icons/hicolor/*/apps/%{name}.png

%changelog
* Fri Jan 01 2027 Newuser Storage M maintainers - 1.0.5-1
- Add native cover actions for upload and cloud search.

* Fri Jan 01 2027 Newuser Storage M maintainers - 1.0.4-1
- Combine storage and transfer preferences and bring account and security controls together.

* Fri Jan 01 2027 Newuser Storage M maintainers - 1.0.3-1
- Put Preferences in Settings and leave the diagnostic action in its pulley menu.

* Fri Jan 01 2027 Newuser Storage M maintainers - 1.0.2-1
- Isolate the PDF renderer from Qt image and font libraries and check JPEG decoding.

* Fri Jan 01 2027 Newuser Storage M maintainers - 1.0.1-1
- Add in-app PDF rendering for Harbour, formatted Office previews, and a media seek bar.

* Fri Jan 01 2027 Newuser Storage M maintainers - 1.0.0-1
- Adopt a fresh package identity, update the MEGA SDK to 10.24.0, and prepare a separate Harbour candidate.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.29-1
- Reuse the loaded tree when saving a sign-in and load account details after opening the drive.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.28-1
- Support larger encrypted file-tree snapshots and process them off the interface thread.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.27-1
- Separate saved-session verification from loading the file tree and report cache save failures.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.26-1
- Save the MEGA node cache alongside SDK status data and allow slow tree loads to complete.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.25-1
- Refresh the open folder when MEGA has caught up after a cached reconnect.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.24-1
- Cache the file tree by default and make reconnect timing opt-in.

* Fri Jan 01 2027 Newuser Storage M maintainers - 0.39.23-1
- Measure saved reconnect stages and protect an optional per-account MEGA node cache.

* Thu Dec 31 2026 Newuser Storage M maintainers - 0.39.21-1
- Rename the app and RPM, refresh the launcher icon, and keep existing account and offline data identities.

* Sat Dec 26 2026 DriveFish M maintainers - 0.39.20-1
- Refine pulley menus, item actions, and multi-select navigation.

* Fri Dec 25 2026 DriveFish M maintainers - 0.39.19-1
- Fix moves to Rubbish and add selection and album actions for photos and videos.

* Thu Dec 24 2026 DriveFish M maintainers - 0.39.18-1
- Refine the photo and Office previews and render basic Markdown formatting.

* Thu Dec 24 2026 DriveFish M maintainers - 0.39.17-1
- Embed the Sailfish photo editor and save photo edits or PDF annotations to MEGA.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.16-1
- Use the built-in viewer for Office files and pass the staged original to external viewers.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.15-1
- Restore document and media previews by passing the correct preview signal argument.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.14-1
- Embed installed Sailfish Documents and Gallery viewers and restore direct system file opening from actions.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.13-1
- Open supported files in Sailfish viewers and simplify Offline and preview controls.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.12-1
- Put saved files first in Offline, simplify interface copy, and complete the translation catalogues.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.11-1
- Handle Secrets deletion permission denials and keep the sign-in pulley clear of the cutout.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.10-1
- Fix Qt D-Bus dispatch of device-code responses and report authentication failures.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.9-1
- Require the device security code for sign-in profile cleanup with optional offline file deletion.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.8-1
- Put remembered sign-in controls on the sign-in page.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.7-1
- Standardise the project documentation and give the prerelease a new RPM version for upgrades.

* Wed Dec 23 2026 DriveFish M maintainers - 0.39.6-1
- Rename the application and RPM. Use the red M on a white badge.
- Display the MEGA SDK version, licence and service terms in About.

* Tue Dec 22 2026 DriveFish M maintainers - 0.39.5-1
- Backport LibRaw safety fixes and retain RAW previews.
- Use installed media support for HEIC and HEVC.
- Record Sailfish package and signing evidence in local builds.

* Tue Dec 22 2026 DriveFish M maintainers - 0.39.4-1
- Update the MEGA SDK and package RAW previews with LibRaw.
- Use installed Sailfish support for HEIC previews and verify the release contents.

* Tue Dec 22 2026 DriveFish M maintainers - 0.39.3-1
- Refine native activation, use validated upload paths and verify release metadata.

* Sun Dec 20 2026 DriveFish M maintainers - 0.39.1-1
- Remove the eight-item upload selection limit.

* Sun Dec 20 2026 DriveFish M maintainers - 0.39.0-1
- Add local folder selection and refine navigation and preview controls.

* Sun Dec 20 2026 DriveFish M maintainers - 0.38.5-1
- Use the approved launcher artwork and simplify sign-in and recovery wording.

* Sun Dec 20 2026 DriveFish M maintainers - 0.38.4-1
- Buffer worker commands, reduce redundant progress notifications and verify release assets.

* Sun Dec 20 2026 DriveFish M maintainers - 0.38.3-1
- Refresh the launcher icon with a blue background, white cloud-fish and a larger MEGA letter.

* Sun Dec 20 2026 DriveFish M maintainers - 0.38.2-1
- Remove the retired test UI and binaries.
- Use current DriveFish M helper names and keep the installed profile identity.

* Sun Dec 20 2026 DriveFish M maintainers - 0.38.1-1
- Install as a separate app with its own sign-in and offline storage.
- Register the Sailfish upload and link handlers.
