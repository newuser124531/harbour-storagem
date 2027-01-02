TEMPLATE = app
TARGET = harbour-storagem
QT += core gui quick qml network dbus concurrent
CONFIG += c++11 link_pkgconfig
contains(CONFIG, storagem_store) {
    DEFINES += STORAGEM_STORE
    PDF_READER = $$PWD/sdk-artifacts/pdf-reader
    !exists($$PDF_READER/libmupdf.a): error("Missing verified PDF reader build inputs")
    INCLUDEPATH += $$PDF_READER/include
    LIBS += $$PDF_READER/libmupdf.a $$PDF_READER/libmupdf-third.a -lm -pthread
    # Qt must resolve its image and font symbols from the Sailfish libraries.
    QMAKE_LFLAGS += -Wl,--gc-sections -Wl,--exclude-libs,libmupdf.a:libmupdf-third.a
    SOURCES += src/pdfpreview.cpp
    HEADERS += src/pdfpreview.h src/closedsync.h
    QMAKE_LFLAGS += -Wl,--disable-new-dtags -Wl,--export-dynamic-symbol=main
    QMAKE_RPATHDIR += /usr/share/harbour-storagem/lib
}
DRIVEFISH_VERSION = $$cat($$PWD/VERSION)
isEmpty(DRIVEFISH_VERSION): error("Missing application version")
DEFINES += DRIVEFISH_VERSION=$$DRIVEFISH_VERSION
DISTFILES += VERSION qml/pages/ProfileCleanupDialog.qml rpm/StorageMSecurityCode.permission
SOURCES += src/devicecoderequest.cpp
HEADERS += src/devicecoderequest.h
PKGCONFIG += sailfishapp sailfishsecrets zlib sqlite3
INCLUDEPATH += /usr/include/Sailfish
VAULT_CRYPTO = $$PWD/sdk-artifacts/vault-crypto
!exists($$VAULT_CRYPTO/libsodium.a): error("Missing verified vault crypto build inputs")
INCLUDEPATH += $$VAULT_CRYPTO/include
LIBS += $$VAULT_CRYPTO/libsodium.a -pthread
SOURCES += src/videopreview.cpp src/officereader.cpp src/mediastream.cpp src/offlinevault.cpp src/rememberedsession.cpp src/liveaccount.cpp src/main.cpp
HEADERS += src/devicefolders.h src/videopreview.h src/mediaworkerprotocol.h src/officereader.h src/mediastream.h src/offlinevault.h src/rememberedsession.h src/uipreferences.h src/session_lifecycle.h src/liveaccount.h src/workerreply.h sdk/drive/drive.h sdk/drive/download.h sdk/drive/upload.h sdk/drive/views.h sdk/drive/progress.h

# Install the Sailjail profile and native application resources.
target.path = /usr/bin
appqml.files = qml
appqml.path = /usr/share/harbour-storagem
desktop.files = harbour-storagem.desktop
desktop.path = /usr/share/applications
INSTALLS += target appqml desktop
icon86.files = icons/86x86/harbour-storagem.png
icon86.path = /usr/share/icons/hicolor/86x86/apps
INSTALLS += icon86
icon108.files = icons/108x108/harbour-storagem.png
icon108.path = /usr/share/icons/hicolor/108x108/apps
INSTALLS += icon108
icon128.files = icons/128x128/harbour-storagem.png
icon128.path = /usr/share/icons/hicolor/128x128/apps
INSTALLS += icon128
icon172.files = icons/172x172/harbour-storagem.png
icon172.path = /usr/share/icons/hicolor/172x172/apps
INSTALLS += icon172
DISTFILES += qml/StartupError.qml tests/qml_syntax.cpp tools/check-qml.sh src/lifecycle.inc src/livebrowser.inc qml/pages/CloudWorkspace.qml qml/pages/CloudFileRow.qml qml/pages/FileActionDialog.qml qml/pages/UploadDialog.qml qml/pages/SettingsPage.qml qml/pages/LiveAccountPage.qml qml/harbour-storagem.qml qml/cover/CoverPage.qml harbour-storagem.desktop rpm/harbour-storagem.spec

DISTFILES += src/vaultstorage.inc src/reconnect.inc src/nodecache.inc src/offlinesync.inc sdk/vault/envelope.h qml/pages/OfflinePage.qml qml/pages/CloudBrowserPage.qml src/accountgui.inc qml/layout.js qml/components/MFIcon.qml qml/components/HubRow.qml qml/components/HeaderAction.qml qml/components/AccountCard.qml qml/pages/CloudGridTile.qml qml/pages/ItemActionsPage.qml qml/pages/CreatePage.qml qml/pages/TransfersPage.qml qml/pages/SessionDialog.qml

HEADERS += src/foldersync.h src/ramworkspace.h sdk/worker/sync_decision.h sdk/worker/mirror_wire.h sdk/worker/sharing.h
DISTFILES += src/foldersync.inc src/sharing.inc sdk/backend/live_sharing.inc
DISTFILES += qml/components/NativeSharing.qml qml/pages/RememberedSignInPage.qml qml/pages/LinkDialog.qml \
             qml/pages/ShareLinkPage.qml qml/pages/SharedUploadPage.qml qml/pages/OfflineFilePage.qml \
             qml/pages/OfflinePreviewPage.qml qml/pages/SyncConfigDialog.qml qml/pages/SyncsPage.qml
HEADERS += sdk/worker/cloud_actions.h
DISTFILES += src/cloudactions.inc src/transferqueue.inc sdk/backend/live_cloud_actions.inc \
             qml/pages/CloudActionDialog.qml qml/pages/VersionsPage.qml qml/pages/SaveEditDialog.qml \
             qml/pages/SyncConflictDialog.qml qml/pages/SyncOptionsDialog.qml
DISTFILES += qml/pages/DrivePullDownMenu.qml \
             qml/pages/FolderOptionsPage.qml qml/pages/ItemDetailsPage.qml \
             qml/pages/AppearancePage.qml qml/pages/CloudAccountPage.qml
DISTFILES += qml/components/ActionControl.qml qml/components/SegmentedControl.qml \
             qml/components/DriveShortcuts.qml qml/components/SelectionControls.qml
DISTFILES += qml/components/WorkspaceHeading.qml qml/components/WorkspaceSection.qml \
             qml/assets/lucide.ttf qml/assets/lucide-LICENSE.txt qml/SourcePreview.js
DISTFILES += qml/components/FallbackGlyph.qml qml/components/TransferSummary.qml qml/pages/SyncSettingsPage.qml
DISTFILES += qml/pages/SelectionActionsPage.qml qml/pages/FolderAccessPage.qml
DISTFILES += qml/pages/FolderMemberDialog.qml qml/pages/TransferDetailsPage.qml
DISTFILES += qml/pages/NativePreviewPage.qml qml/pages/SearchOptionsDialog.qml
DISTFILES += src/mediaworker.cpp qml/viewers/PdfViewport.qml qml/viewers/OfficeTextViewport.qml qml/viewers/MediaViewport.qml
DISTFILES += qml/viewers/GalleryViewport.qml qml/viewers/GalleryPhotoEditor.qml qml/pages/PreviewEditPage.qml
DISTFILES += qml/pages/QueuedTransferPage.qml
DISTFILES += qml/pages/DeviceFolderPage.qml
DISTFILES += qml/pages/EditNodeDetailsDialog.qml
DISTFILES += qml/pages/LinkSettingsDialog.qml
DISTFILES += qml/pages/SaveDownloadDialog.qml
DISTFILES += qml/pages/SyncHistoryPage.qml
DISTFILES += qml/pages/FolderTransferDialog.qml qml/pages/DriveFilesPage.qml
DISTFILES += qml/pages/OfflineLimitDialog.qml

DISTFILES += sdk/backend/live_albums.inc qml/pages/AlbumsPage.qml qml/pages/AlbumNameDialog.qml
DISTFILES += qml/pages/PublicLinkPreviewPage.qml
DISTFILES += sdk/backend/live_activity.inc qml/pages/AccountActivityPage.qml

DISTFILES += sdk/worker/media_wire.h sdk/backend/live_media.inc src/mediapreview.inc
DISTFILES += qml/pages/TransferLimitsDialog.qml

DISTFILES += qml/pages/SavedAccountsPage.qml

DISTFILES += src/unattendedsync.inc rpm/harbour-storagem-sync.desktop rpm/systemd/harbour-storagem-sync.service rpm/systemd/harbour-storagem-sync.timer

DISTFILES += sdk/worker/file_requests.h sdk/backend/live_file_requests.inc sdk/backend/live_request_actions.inc src/filerequestgui.inc qml/pages/FileRequestsPage.qml qml/pages/NewFileRequestDialog.qml

DISTFILES += sdk/worker/session_list.h sdk/backend/live_sessions.inc qml/pages/AccountSessionsPage.qml
HEADERS += src/linkactivation.h sdk/worker/transfer_batch.h
HEADERS += src/applanguage.h
HEADERS += sdk/worker/upload_checkpoint.h
DISTFILES += sdk/worker/drive_mount.inc sdk/backend/live_upload_checkpoint.inc
DISTFILES += qml/pages/EditFileRequestDialog.qml
DISTFILES += qml/pages/ContactSecurityPage.qml
HEADERS += sdk/worker/device_centre.h
DISTFILES += sdk/backend/live_devices.inc qml/pages/DeviceCentrePage.qml
DISTFILES += sdk/backend/live_security.inc qml/pages/AccountSecurityPage.qml
HEADERS += sdk/worker/account_access.h sdk/worker/plans.h
DISTFILES += src/accountaccess.inc qml/pages/AccountAccessPage.qml qml/pages/PlansPage.qml
DISTFILES += qml/pages/PasteDialog.qml
DISTFILES += qml/pages/SyncComparisonPage.qml
DISTFILES += src/apppasscode.inc qml/pages/AppPasscodePage.qml qml/pages/AppUnlock.qml
DISTFILES += qml/pages/AboutPage.qml
TRANSLATIONS += $$files(translations/harbour-storagem_*.ts)

DISTFILES += qml/pages/StorageSettingsPage.qml qml/components/DeviceLocations.qml
DISTFILES += qml/components/PreviewFileMenu.qml
