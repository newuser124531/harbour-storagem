TEMPLATE = app
TARGET = harbour-megafish
QT += core gui quick qml network dbus
CONFIG += c++11 link_pkgconfig
PKGCONFIG += sailfishapp sailfishsecrets zlib
INCLUDEPATH += /usr/include/Sailfish
VAULT_CRYPTO = $$PWD/sdk-artifacts/vault-crypto
!exists($$VAULT_CRYPTO/libsodium.a): error("Missing verified vault crypto build inputs")
INCLUDEPATH += $$VAULT_CRYPTO/include
LIBS += $$VAULT_CRYPTO/libsodium.a -pthread
SOURCES += src/videopreview.cpp src/officereader.cpp src/mediastream.cpp src/offlinevault.cpp src/rememberedsession.cpp src/liveaccount.cpp src/main.cpp src/diagnostics.cpp src/accountpreview.cpp
HEADERS += src/videopreview.h src/mediaworkerprotocol.h src/officereader.h src/mediastream.h src/offlinevault.h src/rememberedsession.h src/uipreferences.h src/session_lifecycle.h src/liveaccount.h src/diagnostics.h src/accountpreview.h src/workerreply.h sdk-probe/drive-next/drive.h sdk-probe/drive-next/download.h sdk-probe/drive-next/upload.h sdk-probe/drive-next/views.h sdk-probe/drive-next/progress.h

# Install the Sailjail profile and native application resources.
target.path = /usr/bin
appqml.files = qml
appqml.path = /usr/share/harbour-megafish
desktop.files = harbour-megafish.desktop
desktop.path = /usr/share/applications
INSTALLS += target appqml desktop
icon86.files = icons/86x86/harbour-megafish.png
icon86.path = /usr/share/icons/hicolor/86x86/apps
INSTALLS += icon86
icon108.files = icons/108x108/harbour-megafish.png
icon108.path = /usr/share/icons/hicolor/108x108/apps
INSTALLS += icon108
icon128.files = icons/128x128/harbour-megafish.png
icon128.path = /usr/share/icons/hicolor/128x128/apps
INSTALLS += icon128
icon256.files = icons/256x256/harbour-megafish.png
icon256.path = /usr/share/icons/hicolor/256x256/apps
INSTALLS += icon256
DISTFILES += qml/StartupError.qml tests/qml_syntax.cpp tools/check-qml.sh src/lifecycle.inc src/livebrowser.inc qml/pages/CloudWorkspace.qml qml/pages/CloudFileRow.qml qml/pages/FileActionDialog.qml qml/pages/UploadDialog.qml qml/pages/SettingsPage.qml qml/pages/LiveAccountPage.qml qml/harbour-megafish.qml qml/pages/DiagnosticsPage.qml qml/pages/AccountPage.qml qml/cover/CoverPage.qml harbour-megafish.desktop rpm/harbour-drivefish-for-mega.spec

DISTFILES += src/vaultstorage.inc src/offlinesync.inc sdk-probe/vault/envelope.h qml/pages/OfflinePage.qml qml/pages/CloudBrowserPage.qml src/accountgui.inc qml/layout.js qml/components/MFIcon.qml qml/components/HubRow.qml qml/components/HeaderAction.qml qml/components/AccountCard.qml qml/pages/CloudGridTile.qml qml/pages/ItemActionsPage.qml qml/pages/CreatePage.qml qml/pages/TransfersPage.qml qml/pages/SessionDialog.qml

HEADERS += src/foldersync.h sdk-probe/live-next/sync_decision.h sdk-probe/live-next/mirror_wire.h sdk-probe/live-next/sharing.h
DISTFILES += src/foldersync.inc src/sharing.inc sdk-probe/disposable-account/live_sharing.inc
DISTFILES += qml/components/NativeSharing.qml qml/pages/RememberedSignInPage.qml qml/pages/LinkDialog.qml \
             qml/pages/ShareLinkPage.qml qml/pages/SharedUploadPage.qml qml/pages/OfflineFilePage.qml \
             qml/pages/OfflinePreviewPage.qml qml/pages/SyncConfigDialog.qml qml/pages/SyncsPage.qml
HEADERS += sdk-probe/live-next/cloud_actions.h
DISTFILES += src/cloudactions.inc src/transferqueue.inc sdk-probe/disposable-account/live_cloud_actions.inc \
             qml/pages/CloudActionDialog.qml qml/pages/VersionsPage.qml qml/pages/SaveEditDialog.qml \
             qml/pages/SyncConflictDialog.qml qml/pages/SyncOptionsDialog.qml
DISTFILES += qml/pages/DrivePullDownMenu.qml \
             qml/pages/FolderOptionsPage.qml qml/pages/ItemDetailsPage.qml \
             qml/pages/AppearancePage.qml qml/pages/CloudAccountPage.qml
DISTFILES += qml/components/ActionControl.qml qml/components/SegmentedControl.qml \
             qml/components/WorkspacePage.qml qml/components/WorkspaceDock.qml \
             qml/components/DriveShortcuts.qml qml/components/SelectionControls.qml
DISTFILES += qml/components/WorkspaceHeading.qml qml/components/WorkspaceSection.qml \
             qml/assets/lucide.ttf qml/assets/lucide-LICENSE.txt qml/SourcePreview.js
DISTFILES += qml/components/FallbackGlyph.qml qml/components/TransferSummary.qml \
             qml/pages/TransferSettingsPage.qml qml/pages/SyncSettingsPage.qml
DISTFILES += qml/pages/SelectionActionsPage.qml qml/pages/FolderAccessPage.qml
DISTFILES += qml/pages/FolderMemberDialog.qml qml/pages/TransferDetailsPage.qml
DISTFILES += qml/pages/NativePreviewPage.qml qml/pages/SearchOptionsDialog.qml
DISTFILES += src/mediaworker.cpp qml/viewers/PdfViewport.qml qml/viewers/OfficeTextViewport.qml qml/viewers/MediaViewport.qml
DISTFILES += qml/pages/QueuedTransferPage.qml
DISTFILES += qml/pages/DeviceFolderPage.qml
DISTFILES += qml/pages/EditNodeDetailsDialog.qml
DISTFILES += qml/pages/LinkSettingsDialog.qml
DISTFILES += qml/pages/SaveDownloadDialog.qml
DISTFILES += qml/pages/SyncHistoryPage.qml
DISTFILES += qml/pages/FolderTransferDialog.qml qml/pages/DriveFilesPage.qml
DISTFILES += qml/pages/OfflineLimitDialog.qml

DISTFILES += sdk-probe/disposable-account/live_albums.inc qml/pages/AlbumsPage.qml qml/pages/AlbumNameDialog.qml
DISTFILES += qml/pages/PublicLinkPreviewPage.qml
DISTFILES += sdk-probe/disposable-account/live_activity.inc qml/pages/AccountActivityPage.qml

DISTFILES += sdk-probe/live-next/media_wire.h sdk-probe/disposable-account/live_media.inc src/mediapreview.inc
DISTFILES += qml/pages/TransferLimitsDialog.qml

DISTFILES += qml/pages/SavedAccountsPage.qml

DISTFILES += src/unattendedsync.inc rpm/harbour-megafish-sync.desktop rpm/systemd/harbour-megafish-sync.service rpm/systemd/harbour-megafish-sync.timer

DISTFILES += sdk-probe/live-next/file_requests.h sdk-probe/disposable-account/live_file_requests.inc sdk-probe/disposable-account/live_request_actions.inc src/filerequestgui.inc qml/pages/FileRequestsPage.qml qml/pages/NewFileRequestDialog.qml

DISTFILES += sdk-probe/live-next/session_list.h sdk-probe/disposable-account/live_sessions.inc qml/pages/AccountSessionsPage.qml
HEADERS += src/linkactivation.h sdk-probe/live-next/transfer_batch.h
HEADERS += src/applanguage.h
HEADERS += sdk-probe/live-next/upload_checkpoint.h
DISTFILES += sdk-probe/live-next/drive_mount.inc sdk-probe/disposable-account/live_upload_checkpoint.inc
DISTFILES += qml/pages/EditFileRequestDialog.qml
DISTFILES += qml/pages/ContactSecurityPage.qml
HEADERS += sdk-probe/live-next/device_centre.h
DISTFILES += sdk-probe/disposable-account/live_devices.inc qml/pages/DeviceCentrePage.qml
DISTFILES += sdk-probe/disposable-account/live_security.inc qml/pages/AccountSecurityPage.qml
HEADERS += sdk-probe/live-next/account_access.h sdk-probe/live-next/plans.h
DISTFILES += src/accountaccess.inc qml/pages/AccountAccessPage.qml qml/pages/PlansPage.qml
DISTFILES += qml/pages/PasteDialog.qml
DISTFILES += qml/pages/SyncComparisonPage.qml
DISTFILES += src/apppasscode.inc qml/pages/AppPasscodePage.qml qml/pages/AppUnlock.qml
DISTFILES += qml/pages/AboutPage.qml
TRANSLATIONS += $$files(translations/harbour-megafish_*.ts)
