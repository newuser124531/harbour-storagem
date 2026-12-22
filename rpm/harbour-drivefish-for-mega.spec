Name: harbour-drivefish-for-mega
# Keep the launcher, executable and installed resources under the package identity.
%global app_identity %{name}
%global __provides_exclude_from ^/usr/libexec/harbour-drivefish-for-mega/image-codecs/.*$
# LibRaw ships beside the preview executable.
%global __requires_exclude ^libraw_r[.]so[.][0-9]+([(]|$)
Version: 0.39.5
Release: 1
Summary: DriveFish for MEGA, a native cloud drive for Sailfish OS
Group: Qt/Qt
License: GPL-3.0-only AND BSD-2-Clause AND BSD-3-Clause AND BSL-1.0 AND ISC AND MIT AND LGPL-2.1-only AND CC-BY-3.0
Source0: %{name}-%{version}.tar.bz2
URL: https://github.com/newuser124531/drivefish-for-mega
Requires: sailfishsilica-qt5
Requires: declarative-transferengine-qt5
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
Unofficial Sailfish OS client for MEGA. Browse photos and folders, search
files, manage public links and run batch actions. Supports transfer
queues, saved accounts, protected sign-in, encrypted offline copies,
two-way folder sync, camera backup, File Requests and scheduled sync.

%prep
%setup -q -n %{name}-%{version}

%build
%qmake5
make %{?_smp_mflags}
linguist="$(qmake -qt=5 -query QT_HOST_BINS)/lrelease"
for catalogue in translations/harbour-drivefish-for-mega_*.ts; do
    "$linguist" -nounfinished "$catalogue" -qm "${catalogue%.ts}.qm"
done
c++ -std=c++11 -O2 -fPIC -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wall -Wextra \
    -pie -Wl,-z,relro,-z,now,-z,noexecstack \
    $(pkg-config --cflags Qt5Core gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
    src/mediaworker.cpp $(pkg-config --libs Qt5Core gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0) \
    -o drivefish-media-worker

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
# Treat the SDK's Qt 5.6 headers as system headers while checking DriveFish with -Werror.
qt_cflags="$(pkg-config --cflags Qt5Core)"
qt_cflags="$(printf '%s\n' "$qt_cflags" | sed -E 's/(^|[[:space:]])-I/\1-isystem /g')"
c++ -std=c++11 -fPIC -O2 -Wall -Wextra -Werror $qt_cflags -Isdk-artifacts/vault-crypto/include \
    tests/offline_vault_test.cpp src/offlinevault.cpp sdk-artifacts/vault-crypto/libsodium.a \
    $(pkg-config --libs Qt5Core) -pthread -o drivefish-offline-test
./drivefish-offline-test
c++ -std=c++11 -fPIC -O2 -Wall -Wextra -Werror $qt_cflags \
    tests/office_reader_test.cpp src/officereader.cpp $(pkg-config --libs Qt5Core zlib) -o drivefish-office-test
./drivefish-office-test
rm -f drivefish-office-test drivefish-offline-test
rm -f drivefish-session-export-test
rm -f drivefish-drive-test drivefish-live-test

%install
%qmake5_install
printf '%%s\n' '%{name} %{version}-%{release}' > %{buildroot}%{_datadir}/%{app_identity}/build-version
install -D -m 0755 drivefish-media-worker %{buildroot}/usr/libexec/harbour-drivefish-for-mega/drivefish-media-worker
install -d %{buildroot}%{_datadir}/%{app_identity}/translations
install -m 0644 translations/languages.json translations/harbour-drivefish-for-mega_*.qm %{buildroot}%{_datadir}/%{app_identity}/translations/
# Private native helpers inherit the launching process’s permissions.
install -D -m 0755 sdk-artifacts/drivefish-live-worker %{buildroot}/usr/libexec/harbour-drivefish-for-mega/drivefish-live-worker
if [ -x sdk-artifacts/image-codecs/drivefish-preview ]; then
    install -d %{buildroot}/usr/libexec/harbour-drivefish-for-mega/image-codecs
    install -m 0755 sdk-artifacts/image-codecs/* %{buildroot}/usr/libexec/harbour-drivefish-for-mega/image-codecs/
fi
install -D -m 0644 rpm/harbour-drivefish-for-mega-sync.desktop %{buildroot}%{_datadir}/applications/harbour-drivefish-for-mega-sync.desktop
for unit in service timer; do
    install -D -m 0644 rpm/systemd/harbour-drivefish-for-mega-sync.$unit %{buildroot}%{_prefix}/lib/systemd/user/harbour-drivefish-for-mega-sync.$unit
done
mkdir -p %{buildroot}%{_prefix}/lib/systemd/user/timers.target.wants
ln -s ../harbour-drivefish-for-mega-sync.timer %{buildroot}%{_prefix}/lib/systemd/user/timers.target.wants/harbour-drivefish-for-mega-sync.timer
mkdir -p %{buildroot}%{_datadir}/%{app_identity}/sdk-notices
cp -a sdk-artifacts/notices/. %{buildroot}%{_datadir}/%{app_identity}/sdk-notices/
install -m 0644 sdk-artifacts/sdk-provenance.json %{buildroot}%{_datadir}/%{app_identity}/sdk-provenance.json
install -m 0644 THIRD_PARTY_NOTICES.md %{buildroot}%{_datadir}/%{app_identity}/THIRD_PARTY_NOTICES.md
install -m 0644 COPYRIGHT %{buildroot}%{_datadir}/%{app_identity}/COPYRIGHT

%files
%defattr(-,root,root,-)
%license LICENSE
%{_bindir}/%{app_identity}
/usr/libexec/harbour-drivefish-for-mega
%{_datadir}/%{app_identity}
%{_datadir}/applications/%{app_identity}.desktop
%{_datadir}/applications/harbour-drivefish-for-mega-sync.desktop
%{_prefix}/lib/systemd/user/harbour-drivefish-for-mega-sync.service
%{_prefix}/lib/systemd/user/harbour-drivefish-for-mega-sync.timer
%{_prefix}/lib/systemd/user/timers.target.wants/harbour-drivefish-for-mega-sync.timer
%{_datadir}/icons/hicolor/*/apps/%{app_identity}.png

%changelog
* Tue Dec 22 2026 DriveFish maintainers - 0.39.5-1
- Backport LibRaw safety fixes and retain RAW previews.
- Use installed media support for HEIC and HEVC.
- Record Sailfish package and signing evidence in local builds.

* Tue Dec 22 2026 DriveFish maintainers - 0.39.4-1
- Update the MEGA SDK and package RAW previews with LibRaw.
- Use installed Sailfish support for HEIC previews and verify the release contents.

* Tue Dec 22 2026 DriveFish maintainers - 0.39.3-1
- Refine native activation, use validated upload paths and verify release metadata.

* Sun Dec 20 2026 DriveFish maintainers - 0.39.1-1
- Remove the eight-item upload selection limit.

* Sun Dec 20 2026 DriveFish maintainers - 0.39.0-1
- Add local folder selection and refine navigation and preview controls.

* Sun Dec 20 2026 DriveFish maintainers - 0.38.5-1
- Use the approved launcher artwork and simplify sign-in and recovery wording.

* Sun Dec 20 2026 DriveFish maintainers - 0.38.4-1
- Buffer worker commands, reduce redundant progress notifications and verify release assets.

* Sun Dec 20 2026 DriveFish maintainers - 0.38.3-1
- Refresh the launcher icon with a blue background, white cloud-fish and a larger MEGA letter.

* Sun Dec 20 2026 DriveFish maintainers - 0.38.2-1
- Remove the retired test UI and binaries.
- Use current DriveFish helper names and keep the installed profile identity.

* Sun Dec 20 2026 DriveFish maintainers - 0.38.1-1
- Install as a separate app with its own sign-in and offline storage.
- Register the Sailfish upload and link handlers.
