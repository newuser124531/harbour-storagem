#pragma once
#include <atomic>
#include <QObject>
#include <QRectF>
#include <QMap>
#include <vector>
#include <QProcess>
#include <QTimer>
#include <QElapsedTimer>
#include <QFile>
#include <QFileSystemWatcher>
#include <QTemporaryDir>
#include <QStringList>
#include <QVariant>
#include <QUrl>
#include <QNetworkConfigurationManager>
#include <memory>
#include "rememberedsession.h"
#include "devicecoderequest.h"
#include "offlinevault.h"
#include <QQueue>
#include <QHash>
#include <QSet>
class MediaStream;
class UiPreferences;
struct FolderSync;
// Saved tokens use Sailfish Secrets. Offline data uses the account-bound vault.
class LiveAccount : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList transferQueue READ transferQueue NOTIFY changed)
    Q_PROPERTY(QString pendingFolderCopy READ pendingFolderCopy NOTIFY changed)
    Q_PROPERTY(bool pendingFolderUpload READ pendingFolderUpload NOTIFY changed)
    Q_PROPERTY(QString transferDisplayName READ transferDisplayName NOTIFY changed)
    Q_PROPERTY(bool transferIsDownload READ transferIsDownload NOTIFY changed)
    Q_PROPERTY(bool queueRunning READ queueRunning NOTIFY changed)
    Q_PROPERTY(bool queueWaitingForNetwork READ queueWaitingForNetwork NOTIFY changed)
    Q_PROPERTY(bool downloadWaitingForNetwork READ downloadWaitingForNetwork NOTIFY changed)
    Q_PROPERTY(int activeQueueTransfers READ activeQueueTransfers NOTIFY changed)
    Q_PROPERTY(QVariantMap accountActivity READ accountActivity NOTIFY changed)
    Q_PROPERTY(QVariantMap contactSecurity READ contactSecurity NOTIFY changed)
    Q_PROPERTY(QVariantList deviceBackups READ deviceBackups NOTIFY changed)
    Q_PROPERTY(int deviceBackupPage READ deviceBackupPage NOTIFY changed)
    Q_PROPERTY(bool deviceBackupsMore READ deviceBackupsMore NOTIFY changed)
    Q_PROPERTY(int accountTwoFactor READ accountTwoFactor NOTIFY changed)
    Q_PROPERTY(QString accountTwoFactorSeed READ accountTwoFactorSeed NOTIFY changed)
    Q_PROPERTY(QVariantMap publicPreview READ publicPreview NOTIFY changed)
    Q_PROPERTY(QVariantList albums READ albums NOTIFY changed)
    Q_PROPERTY(int albumOffset READ albumOffset NOTIFY changed)
    Q_PROPERTY(bool moreAlbums READ moreAlbums NOTIFY changed)
    Q_PROPERTY(QVariantList fileVersions READ fileVersions NOTIFY changed)
    Q_PROPERTY(int versionPage READ versionPage NOTIFY changed)
    Q_PROPERTY(bool moreVersions READ moreVersions NOTIFY changed)
    Q_PROPERTY(QVariantList folderAccess READ folderAccess NOTIFY changed)
    Q_PROPERTY(QString folderAccessId READ folderAccessId NOTIFY changed)
    Q_PROPERTY(int accessPage READ accessPage NOTIFY changed)
    Q_PROPERTY(bool moreAccessMembers READ moreAccessMembers NOTIFY changed)
    Q_PROPERTY(bool folderAccessReady READ folderAccessReady NOTIFY changed)
    Q_PROPERTY(QVariantMap nodeInfo READ nodeInfo NOTIFY changed)
    Q_PROPERTY(QString nodeInfoId READ nodeInfoId NOTIFY changed)
    Q_PROPERTY(QVariantList syncPairs READ syncPairs NOTIFY changed)
    Q_PROPERTY(QVariantList resolvableConflicts READ resolvableConflicts NOTIFY changed)
    Q_PROPERTY(QStringList syncConflicts READ syncConflicts NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString report READ report NOTIFY changed)
    Q_PROPERTY(bool idle READ idle NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool mfa READ mfa NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool appForeground READ foreground NOTIFY changed)
    Q_PROPERTY(bool appPasscodeEnabled READ appPasscodeEnabled NOTIFY changed)
    Q_PROPERTY(bool appLocked READ appLocked NOTIFY changed)
    Q_PROPERTY(QString appPasscodeMessage READ appPasscodeMessage NOTIFY changed)
    Q_PROPERTY(bool sessionActive READ sessionActive NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool downloading READ downloading NOTIFY changed)
    Q_PROPERTY(bool canCancelTransfer READ canCancelTransfer NOTIFY changed)
    Q_PROPERTY(bool canPauseFileTransfer READ canPauseFileTransfer NOTIFY changed)
    Q_PROPERTY(bool filePauseRequested READ filePauseRequested NOTIFY progressChanged)
    Q_PROPERTY(bool transferring READ transferring NOTIFY changed)
    Q_PROPERTY(int transferPercent READ transferPercent NOTIFY progressChanged)
    Q_PROPERTY(QString transferDetail READ transferDetail NOTIFY progressChanged)
    Q_PROPERTY(bool mutating READ mutating NOTIFY changed)
    Q_PROPERTY(bool canMutate READ canMutate NOTIFY changed)
    Q_PROPERTY(bool canTrash READ canTrash NOTIFY changed)
    Q_PROPERTY(QString cloudDriveRoot READ cloudDriveRoot NOTIFY changed)
    Q_PROPERTY(QString driveFilesRule READ driveFilesRule NOTIFY changed)
    Q_PROPERTY(QString driveFilesPath READ driveFilesPath NOTIFY changed)
    Q_PROPERTY(QString driveMountPath READ driveMountPath NOTIFY changed)
    Q_PROPERTY(bool canWriteShared READ canWriteShared NOTIFY changed)
    Q_PROPERTY(bool canRenameShared READ canRenameShared NOTIFY changed)
    Q_PROPERTY(QString incomingAccess READ incomingAccess NOTIFY changed)
    Q_PROPERTY(QStringList localFiles READ localFiles NOTIFY changed)
    Q_PROPERTY(QString driveTitle READ driveTitle NOTIFY changed)
    Q_PROPERTY(QString driveRange READ driveRange NOTIFY changed)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
    Q_PROPERTY(QVariantList browserEntries READ browserEntries NOTIFY changed)
    Q_PROPERTY(bool reconnectRefreshReady READ reconnectRefreshReady NOTIFY changed)
    Q_PROPERTY(bool canAppendBrowserPage READ canAppendBrowserPage NOTIFY changed)
    Q_PROPERTY(bool earlierBrowserWindow READ earlierBrowserWindow NOTIFY changed)
    Q_PROPERTY(int selectionLimit READ selectionLimit CONSTANT)
    Q_PROPERTY(int listingPageSize READ listingPageSize CONSTANT)
    Q_PROPERTY(bool hasParent READ hasParent NOTIFY changed)
    Q_PROPERTY(QString parentId READ parentId NOTIFY changed)
    Q_PROPERTY(bool hasPrevious READ hasPrevious NOTIFY changed)
    Q_PROPERTY(bool hasNext READ hasNext NOTIFY changed)
    Q_PROPERTY(QString viewTerm READ viewTerm NOTIFY changed)
    Q_PROPERTY(QString viewMode READ viewMode NOTIFY changed)
    Q_PROPERTY(QString sortLabel READ sortLabel NOTIFY changed)
    Q_PROPERTY(QString sortOrder READ sortOrder NOTIFY changed)
    Q_PROPERTY(QString folderId READ folderId NOTIFY changed)
    Q_PROPERTY(QString clipboardLabel READ clipboardLabel NOTIFY changed)
    Q_PROPERTY(bool canPaste READ canPaste NOTIFY changed)
    Q_PROPERTY(bool clipboardCopies READ clipboardCopies NOTIFY changed)
    Q_PROPERTY(bool clipboardSingle READ clipboardSingle NOTIFY changed)
    Q_PROPERTY(QVariantMap pasteCollision READ pasteCollision NOTIFY changed)
    Q_PROPERTY(bool canPlaceSharedMove READ canPlaceSharedMove NOTIFY changed)
    Q_PROPERTY(QVariantMap accountInfo READ accountInfo NOTIFY changed)
    Q_PROPERTY(QVariantList megaPlans READ megaPlans NOTIFY changed)
    Q_PROPERTY(QVariantList transferHistory READ transferHistory NOTIFY changed)
    Q_PROPERTY(QVariantList fileRequests READ fileRequests NOTIFY changed)
    Q_PROPERTY(QVariantList accountSessions READ accountSessions NOTIFY changed)
    Q_PROPERTY(QVariantList savedAccounts READ savedAccounts NOTIFY changed)
    Q_PROPERTY(QString selectedAccount READ selectedAccount NOTIFY changed)
    Q_PROPERTY(bool unattendedSync READ unattendedSync NOTIFY changed)
    Q_PROPERTY(bool hasSavedSession READ hasSavedSession NOTIFY changed)
    Q_PROPERTY(bool canRestoreSaved READ canRestoreSaved NOTIFY changed)
    Q_PROPERTY(QVariantMap aboutInfo READ aboutInfo CONSTANT)
    Q_PROPERTY(bool canUnlockOfflineStorage READ canUnlockOfflineStorage NOTIFY changed)
    Q_PROPERTY(bool canForgetSaved READ canForgetSaved NOTIFY changed)
    Q_PROPERTY(bool canCleanUpSavedProfile READ canCleanUpSavedProfile NOTIFY changed)
    Q_PROPERTY(bool storeBuild READ storeBuild CONSTANT)
    Q_PROPERTY(bool canStartFreshSignIn READ canStartFreshSignIn NOTIFY changed)
    Q_PROPERTY(bool secureStorageAvailable READ secureStorageAvailable NOTIFY changed)
    Q_PROPERTY(QString queuedUploadFolder READ queuedUploadFolder NOTIFY changed)
    Q_PROPERTY(QString queuedUploadFolderId READ queuedUploadFolderId NOTIFY changed)
    Q_PROPERTY(int sharedFileCount READ sharedFileCount NOTIFY changed)
    Q_PROPERTY(QStringList sharedFileNames READ sharedFileNames NOTIFY changed)
    Q_PROPERTY(QString sharedUploadMessage READ sharedUploadMessage NOTIFY changed)
    Q_PROPERTY(bool sharedUploading READ sharedUploading NOTIFY changed)
    Q_PROPERTY(bool canRemember READ canRemember NOTIFY changed)
    Q_PROPERTY(bool canRememberOnSignIn READ canRememberOnSignIn NOTIFY changed)
    Q_PROPERTY(bool usingSavedSignIn READ usingSavedSignIn NOTIFY changed)
    Q_PROPERTY(bool restoringSavedSignIn READ restoringSavedSignIn NOTIFY changed)
    Q_PROPERTY(bool storageBusy READ storageBusy NOTIFY changed)
    Q_PROPERTY(bool unlockingSavedSignIn READ unlockingSavedSignIn NOTIFY changed)
    Q_PROPERTY(QString storageMessage READ storageMessage NOTIFY changed)
    Q_PROPERTY(QString offlineStorageMessage READ offlineStorageMessage NOTIFY changed)
    Q_PROPERTY(bool offlineReady READ offlineReady NOTIFY changed)
    Q_PROPERTY(QString offlineUsageText READ offlineUsage NOTIFY changed)
    Q_PROPERTY(qreal offlineUsageRatio READ offlineUsageRatio NOTIFY changed)
    Q_PROPERTY(bool syncing READ syncing NOTIFY changed)
    Q_PROPERTY(QVariantMap syncComparison READ syncComparison NOTIFY changed)
    Q_PROPERTY(bool canSync READ canSync NOTIFY changed)
    Q_PROPERTY(QVariantList offlineCopies READ offlineCopies NOTIFY changed)
public:
    enum class Mode { Interactive, BackgroundSync };
    explicit LiveAccount(UiPreferences& prefs, Mode mode, QObject* parent = nullptr);
    void runUnattended(bool watch);
    ~LiveAccount() override;
    QString status()const{return status_;}
    QString report()const{return log_.join(QLatin1Char('\n'));}
    bool idle()const{return !process_;}
    bool ready()const{return phase_==Ready&&foreground()&&!busy();}
    bool mfa()const{return phase_==Mfa&&foreground()&&!busy();}
    bool sessionActive()const{return phase_==Active;}
    bool active()const{return sessionActive()&&foreground();}
    bool busy()const{return expected_!=None||syncing()||offlineMoveTimer_.isActive();}
    bool downloading()const{return expected_==DownloadReply;}
    bool transferIsDownload()const{return downloading()||(expected_==TransferBatchReply&&!queueBatchUpload_);}
    bool transferring()const{return expected_==DownloadReply||expected_==UploadReply||
        (expected_==QueuedUploadReply||expected_==TransferBatchReply||(expected_==SyncWriteReply&&transferTotal_>0));}
    int transferPercent()const{return transferPercent_;}
    QString transferDetail()const{return transferDetail_;}
    bool mutating()const{return expected_==UploadReply||expected_==FolderReply||expected_==ManageReply||
        expected_==QueuedUploadReply||(expected_==TransferBatchReply&&queueBatchUpload_)||
        (expected_==FileRequestReply&&fileRequestAction_!="CHECK")||
        (expected_==FileRequestCatalogReply&&requestCatalogAction_=="UPDATE");}
    QString incomingAccess()const{return viewMode_=="SHARED"?incomingAccess_:QString();}
    bool canWriteShared() const{return active()&&!busy()&&(incomingAccess()=="WRITE"||incomingAccess()=="FULL");}
    bool canRenameShared() const{return canWriteShared()&&incomingAccess()=="FULL";}
    bool canMutate()const{return active()&&!busy()&&!id_.isEmpty()&&viewMode_.isEmpty();}
    bool canTrash() const;
    QString cloudDriveRoot()const{return active()?rootFolderId_:QString();}
    QString driveFilesRule()const;
    QString driveFilesPath()const;
    QString driveMountPath()const;
    Q_INVOKABLE QString availableDriveMount()const{return driveMountPath();}
    Q_INVOKABLE bool openDriveMount();
    Q_INVOKABLE void copyDrivePath(bool live);
    Q_INVOKABLE void copySyncPath(const QString& rule);
    Q_PROPERTY(bool folderGrid READ folderGrid NOTIFY changed)
    bool folderGrid() const;
    Q_INVOKABLE void setFolderGrid(bool grid);
    QString viewTerm()const{return viewTerm_;}
    QString viewMode()const{return viewMode_;}
    QString sortLabel()const;
    QString sortOrder()const{return sort_;}
    QString folderId()const{return id_;}
    QString clipboardLabel()const{return pickLabel_;}
    bool canPaste()const{return canMutate()&&!pickIds_.isEmpty()&&id_!=pickFolder_&&!pickIds_.contains(id_);}
    bool clipboardCopies()const{return pickCopy_;}
    bool clipboardSingle()const{return pickIds_.size()==1;}
    QVariantMap pasteCollision() const;
    bool canPlaceSharedMove() const {return canRenameShared()&&!sharedMoveId_.isEmpty()&&viewTerm_!=sharedMoveFolder_&&viewTerm_!=sharedMoveId_;}
    Q_INVOKABLE void pickSharedMove(const QString& id);
    Q_INVOKABLE bool placeSharedMove();
    QVariantMap accountInfo()const{return accountInfo_;}
    QVariantList megaPlans()const{return active()?megaPlans_:QVariantList();}
    Q_INVOKABLE void fetchMegaPlans();
    QVariantList transferHistory() const;
    QString transferDisplayName()const{return active()?transferName_:QString();}
    QVariantList fileRequests() const;
    Q_INVOKABLE bool canCreateFileRequest(const QString& folder) const;
    Q_INVOKABLE void createFileRequest(const QString& folder,const QString& title,
                                        const QString& description,const QString& name);
    Q_INVOKABLE void copyFileRequest(const QString& folder);
    Q_INVOKABLE void stopFileRequest(const QString& folder);
    Q_INVOKABLE void stopListedFileRequest(const QString& page);
    Q_INVOKABLE void openWebFileRequests();
    Q_INVOKABLE void refreshFileRequests();
    Q_INVOKABLE void editFileRequest(const QString& page,bool copyLink=false);
    Q_INVOKABLE void updateFileRequest(const QString& page,const QString& title,const QString& description,
        const QString& name,const QString& expiry,const QString& bytes,bool filesOnly);
    QVariantList accountSessions() const{return active()?accountSessions_:QVariantList();}
    Q_INVOKABLE void fetchAccountSessions();
    Q_INVOKABLE void revokeAccountSession(const QString& session);
    QVariantList savedAccounts() const{return remembered_.accounts();}
    QString selectedAccount() const{return remembered_.profile();}
    bool unattendedSync() const { return !unattendedProfile().isEmpty(); }
    QString unattendedProfile() const;
    void releaseForClosedSync();
    int closedSyncInterval() const;
    Q_INVOKABLE void selectAccount(const QString& profile);
    Q_INVOKABLE void renameSavedAccount(const QString& profile,const QString& label);
    Q_INVOKABLE void setUnattendedSync(bool enabled);
    bool hasSavedSession()const{return remembered_.hasRecord();}
    bool canRestoreSaved()const {
        return idle() && !profileCleanup_ && !switchingAccount_ && foreground() && !screenOff_ && !touchLocked_ &&
               remembered_.canRestore();
    }
    bool canForgetSaved() const {
        return !profileCleanup_ && foreground() && !busy() && (idle() || active()) && remembered_.canErase();
    }
    bool canCleanUpSavedProfile() const {
        return (!storeBuild() || appPasscodeEnabled()) &&
            !profileCleanup_ && foreground() && !screenOff_ && !touchLocked_ && idle() &&
            !busy() && remembered_.canErase(true);
    }
    bool storeBuild() const {
#ifdef STORAGEM_STORE
        return true;
#else
        return false;
#endif
    }
    bool canStartFreshSignIn() const {
        return idle() && !storageBusy() && remembered_.removalPending() && remembered_.canSelect(QString());
    }
    bool canRemember()const {
        return active() && !busy() && (remembered_.canSave() ||
            (!usingSavedSession_ && remembered_.canRefresh() && offlineReady() &&
             remembered_.ownsCollection(offline_.slot_)));
    }
    bool canRememberOnSignIn() const {
        return sharedPaths_.isEmpty() && !storageBusy() && (remembered_.canSave() ||
            (remembered_.canRefresh() && offlineReady() && remembered_.ownsCollection(offline_.slot_)));
    }
    bool usingSavedSignIn() const { return usingSavedSession_; }
    bool secureStorageAvailable()const{return remembered_.available();}
    QString queuedUploadFolder()const{return queuedUploadLabel_;}
    QString queuedUploadFolderId()const{return queuedUploadFolder_;}
    int sharedFileCount()const{return sharedPaths_.size();}
    QStringList sharedFileNames() const;
    QString sharedUploadMessage()const{return sharedUploadMessage_;}
    bool sharedUploading()const{return sharedUpload_;}
    bool storageBusy()const{return profileCleanup_ || remembered_.busy() || offlineMoveTimer_.isActive();}
    bool unlockingSavedSignIn()const{return remembered_.unlocking()||restoringSaved_;}
    bool restoringSavedSignIn() const { return restoringSaved_; }
    QString storageMessage()const{return remembered_.message().isEmpty() ? storageStatus_ : remembered_.message();}
    bool canUnlockOfflineStorage() const;
    QString offlineStorageMessage() const;
    bool offlineReady()const {
        return foreground() && !screenOff_ && !touchLocked_ && offline_.ready() &&
               (!sessionActive() || offline_.accepts(accountIdentity_));
    }
    bool syncing()const{return bool(offlineJob_)||bool(folderSync_);}
    bool canSync()const{return active()&&!busy()&&offlineReady()&&offline_.accepts(accountIdentity_);}
    QVariantList offlineCopies()const;
    QStringList localFiles()const{return localFiles_;}
    QString driveTitle()const{return title_;}
    QString driveRange()const;
    QVariantList entries()const{return entries_;}
    QVariantList browserEntries()const{return id_.isEmpty()?QVariantList():browserEntries_;}
    bool reconnectRefreshReady() const {
        return reconnectRefreshPending_ && active() && !screenOff_ && !touchLocked_ &&
               !busy() && !id_.isEmpty();
    }
    bool canAppendBrowserPage() const;
    bool earlierBrowserWindow()const{return browserStart_>0;}
    int selectionLimit() const;
    int listingPageSize() const;
    QString parentId()const{return parent_;}
    bool hasParent()const{return !parent_.isEmpty()&&parent_!=QStringLiteral("-");}
    bool hasPrevious()const{return offset_>0;}
    bool hasNext()const{return offset_+entries_.size()<total_;}
    QVariantList syncPairs() const;
    QVariantList transferQueue() const;
    bool queueRunning() const { return queueRunning_; }
    int activeQueueTransfers()const{return queuedTransfer_?qMax(1,int(queueBatchStages_.size())):0;}
    Q_INVOKABLE void discardQueuedDownloadProgress(int index);
    QString pendingFolderCopy()const;
    bool pendingFolderUpload()const;
    Q_INVOKABLE void resumeFolderCopy(bool allowRetry);
    Q_INVOKABLE void forgetFolderCopy();
    Q_INVOKABLE void queueDownloads(const QStringList& ids);
    Q_INVOKABLE void queueUpload(const QString& filename);
    Q_INVOKABLE bool queueDeviceUploads(const QStringList& paths,const QString& folderId);
    Q_INVOKABLE void runTransferQueue();
    Q_INVOKABLE bool allowQueuedUploadRetry(int index);
    bool queueWaitingForNetwork() const;
    bool downloadWaitingForNetwork() const;
    Q_INVOKABLE void cancelDeferredDownload();
    Q_INVOKABLE void pauseTransferQueue();
    Q_INVOKABLE void removeQueuedTransfer(int index);
    Q_INVOKABLE bool moveQueuedTransfer(int index,int destination);
    Q_INVOKABLE void clearTransferHistory();
    Q_INVOKABLE QString transferSize(const QString& bytes) const;
    QVariantList fileVersions() const { return active() ? fileVersions_ : QVariantList(); }
    int accountTwoFactor() const { return active()?accountTwoFactor_:-1; }
    QString accountTwoFactorSeed() const { return active()&&!screenOff_&&!touchLocked_?accountTwoFactorSeed_:QString(); }
    Q_INVOKABLE void fetchAccountSecurity();
    Q_INVOKABLE void startTwoFactorSetup();
    Q_INVOKABLE void setAccountTwoFactor(bool enable,const QString& pin);
    Q_INVOKABLE void changeAccountPassword(const QString& oldPassword,const QString& newPassword,const QString& pin);
    Q_INVOKABLE void clearAccountSecurity();
    QVariantList deviceBackups() const { return active()?deviceBackups_:QVariantList(); }
    int deviceBackupPage()const{return deviceBackupPage_;}
    bool deviceBackupsMore()const{return deviceBackupsMore_;}
    Q_INVOKABLE void fetchDeviceBackups(int page=0);
    Q_INVOKABLE void changeDeviceBackup(const QString& id,bool pause);
    QVariantMap contactSecurity() const { return active()?contactSecurity_:QVariantMap(); }
    Q_INVOKABLE void fetchContactSecurity(const QString& id);
    Q_INVOKABLE void verifyContactSecurity(const QString& id,const QString& fingerprint);
    QVariantMap accountActivity() const{return accountActivity_;}
    Q_INVOKABLE void fetchActivity(const QString& collection,int offset);
    Q_INVOKABLE void changeActivity(const QString& action,const QString& value);
    QVariantList albums() const{return albums_;}
    int albumOffset() const{return albumOffset_;}
    bool moreAlbums() const{return albumOffset_+albums_.size()<albumTotal_;}
    Q_INVOKABLE void fetchAlbums(int offset=0);
    Q_INVOKABLE void shareAlbum(const QString& id, bool remove);
    Q_INVOKABLE void changeAlbum(const QString& operation,const QString& id,const QString& value);
    Q_INVOKABLE void changeAlbumItems(const QString& operation,const QString& id,const QStringList& items);
    Q_INVOKABLE void fetchFileVersions(const QString& id, int page=0);
    int versionPage() const{return versionPage_;}
    bool moreVersions() const{return moreVersions_;}
    Q_INVOKABLE void changeFileVersion(const QString& id, const QString& version, bool remove);
    Q_INVOKABLE void viewFileVersion(const QString& id,const QString& version,bool preview);
    Q_INVOKABLE void inviteToFolder(const QString& id, const QString& email, const QString& access);
    Q_INVOKABLE void fetchFolderAccess(const QString& id, int page=0);
    int accessPage() const{return accessPage_;}
    bool moreAccessMembers() const{return moreAccessMembers_;}
    Q_INVOKABLE void setFolderAccess(const QString& id,const QString& email,const QString& access);
    Q_INVOKABLE void fetchNodeInfo(const QString& id);
    Q_INVOKABLE void setNodeInfo(const QString& id,int label,const QString& description);
    QVariantMap nodeInfo()const{return active()?nodeInfo_:QVariantMap();}
    QString nodeInfoId()const{return active()?nodeInfoId_:QString();}
    QVariantList folderAccess()const{return active()?folderAccess_:QVariantList();}
    QString folderAccessId()const{return folderAccessId_;}
    bool folderAccessReady()const{return active()&&folderAccessReady_;}
    QVariantMap publicPreview() const{return publicPreview_;}
    Q_INVOKABLE bool previewPublicLink(const QString& link,const QString& key,const QString& password);
    Q_INVOKABLE void browsePublicPreview(const QString& folder,int offset);
    Q_INVOKABLE void importPublicPreview(const QString& selection=QString());
    QStringList syncConflicts() const { return syncConflicts_; }
    void expectSharedItems();
    Q_INVOKABLE void addSyncPair(const QString& folder,int mode,const QString& localFolder,bool filesMirror=false);
    QVariantList resolvableConflicts() const { return offlineReady() ? resolvableConflicts_ : QVariantList(); }
    Q_INVOKABLE void resolveSyncConflict(const QString& path, int choice);
    Q_INVOKABLE void compareSyncConflict(const QString& rule,const QString& path);
    Q_INVOKABLE void clearSyncComparison();
    QVariantMap syncComparison() const { return foreground()&&!screenOff_&&!touchLocked_?syncComparison_:QVariantMap(); }
    Q_INVOKABLE void configureSyncPair(const QString& rule, int minutes, bool wifiOnly,
                                      const QString& exclusions,int cameraContents,const QString& cameraSource,bool chargingOnly=false);
    Q_INVOKABLE void runSyncPair(const QString& rule);
    Q_INVOKABLE void setSyncPairPaused(const QString& rule,bool paused);
    Q_INVOKABLE void removeSyncPair(const QString& rule);
    Q_INVOKABLE void openSyncDirectory(const QString& rule);
    Q_INVOKABLE void retargetCameraBackup(const QString& rule,const QString& folder);
    Q_INVOKABLE void copyFolderFromDevice(const QString& folder,const QString& deviceDirectory);
    Q_INVOKABLE void copyFolderToDevice(const QString& folder,const QString& deviceDirectory);
    Q_INVOKABLE QVariantList syncHistory(const QString& rule) const;
    Q_INVOKABLE QVariantList syncRunItems(const QString& rule, int index, const QString& timestamp) const;
    Q_INVOKABLE void remember();
    Q_INVOKABLE void restoreSaved();
    Q_INVOKABLE void restoreSilently();
    Q_INVOKABLE void unlockOfflineStorage();
    Q_INVOKABLE void cancelSavedUnlock();
    Q_INVOKABLE void forgetSaved();
    Q_INVOKABLE void cleanUpSavedProfile(const QString& profile, bool deleteCopies);
    Q_INVOKABLE void cleanUpWithAppPasscode(const QString& profile, bool deleteCopies, const QString& passcode);
    Q_INVOKABLE void refreshAccount();
    Q_INVOKABLE void arm();
    Q_INVOKABLE void login(const QString& email,const QString& password,bool usePassword,bool rememberSignIn);
    Q_INVOKABLE void confirmMfa(const QString& code);
    Q_INVOKABLE void accountAccess(const QString& action,const QString& first,const QString& second,
                                    const QString& third,const QString& fourth);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void download(const QString& id);
    Q_INVOKABLE void downloadTo(const QString& id,const QString& folder,const QString& name,bool resume=false);
    Q_INVOKABLE void discardDownloadProgress(const QString& id,const QString& folder,const QString& name);
    Q_INVOKABLE void openFile(const QString& id);
    Q_INVOKABLE void shareFile(const QString& id);
    Q_INVOKABLE void shareLink(const QString& id,bool remove);
    Q_INVOKABLE void protectPublicLink(const QString& id,const QString& password);
    Q_INVOKABLE void expirePublicLink(const QString& id,int days);
    Q_INVOKABLE void setThumbnailCandidates(const QStringList& ids);
    Q_INVOKABLE QUrl thumbnail(const QString& id) const;
    Q_INVOKABLE void receiveSharedItems(const QVariantList& items);
    Q_INVOKABLE void rejectSharedLink();
    void noteSharedLink(){shareIntakeSeen_=true;}
    Q_INVOKABLE QVariantList deviceUploadItems(int location,const QString& path) const;
    Q_INVOKABLE QString deviceFolderRoot(int location) const;
    Q_INVOKABLE bool selectableDeviceFolder(const QString& path, bool writable) const;
    Q_INVOKABLE bool setDefaultStorageFolder(bool sync,const QString& path);
    Q_INVOKABLE void uploadDeviceFiles(const QStringList& paths,const QString& folderId);
    Q_INVOKABLE QVariantMap pickedDeviceFile(const QString& path);
    Q_INVOKABLE void sendSharedFiles(const QString& folderId);
    Q_INVOKABLE void discardSharedFiles();
    Q_INVOKABLE bool previewOffline(const QString& id,const QString& file);
    Q_INVOKABLE void openWithOffline(const QString& id,const QString& file);
    Q_INVOKABLE bool canPreview(const QVariantMap& entry) const;
    Q_INVOKABLE bool canAddToAlbum(const QVariantMap& entry) const;
    Q_INVOKABLE bool canPreviewImage(const QVariantMap& entry) const;
    Q_INVOKABLE void previewCloud(const QString& id);
    Q_INVOKABLE void openWithCloud(const QString& id);
    Q_INVOKABLE bool canStream(const QVariantMap& entry) const;
    Q_INVOKABLE void streamCloud(const QString& id);
    Q_INVOKABLE void releasePreview(int ticket);
    Q_INVOKABLE void releasePreviewWhenDestroyed(QObject* viewer, int ticket);
    Q_INVOKABLE void previewNextPhoto(const QString& id, int ticket);
    Q_INVOKABLE QUrl sailfishPdfViewer(const QUrl& source) const;
    Q_INVOKABLE QVariantMap readOfficePreview(const QUrl& source) const;
    Q_INVOKABLE bool openStagedPreview(int ticket, const QString& name);
    Q_INVOKABLE QVariantMap previewEditInfo(int ticket) const;
    Q_INVOKABLE QUrl preparePreviewEdit(int ticket);
    Q_INVOKABLE bool renderPhotoEdit(int ticket, QRectF crop, int turns, int brightness, int contrast);
    Q_INVOKABLE bool previewEditReady(int ticket) const;
    Q_INVOKABLE void discardPreviewEdit(int ticket);
    Q_INVOKABLE bool savePreviewEdit(int ticket, bool newVersion, const QString& folder, const QString& name);
    Q_INVOKABLE void openTransfer(const QString& id);
    Q_INVOKABLE void revisitFolder(const QString& id);
    Q_INVOKABLE void pinOffline(const QString& id);
    Q_INVOKABLE void pinOfflineSelection(const QStringList& ids);
    Q_INVOKABLE void pinCurrentFolder();
    Q_INVOKABLE void syncOffline(const QString& id);
    Q_INVOKABLE void syncDueOffline();
    Q_INVOKABLE QVariantList offlineFiles(const QString& id) const;
    Q_INVOKABLE QString offlineUsage() const;
    qreal offlineUsageRatio() const;
    Q_INVOKABLE int offlineLimitMiB() const;
    Q_INVOKABLE QVariantMap offlineStorage(const QString& chosen=QString()) const;
    Q_INVOKABLE void changeOfflineStorage(const QString& volume, int limit);
    Q_INVOKABLE void setOfflineLimitMiB(int limit);
    Q_INVOKABLE void saveLocalEdit(const QString& filename);
    Q_INVOKABLE void publishOfflineEdit(const QString& copyId,const QString& objectId,const QString& filename);
    Q_INVOKABLE void exportOfflineFolder(const QString& id);
    Q_INVOKABLE void exportOffline(const QString& id,const QString& file);
    Q_INVOKABLE void shareOffline(const QString& id,const QString& file);
    Q_INVOKABLE void copyLink(const QString& link);
    Q_INVOKABLE void copyLinkPart(const QString& link,bool key);
    Q_INVOKABLE void pauseCurrentSync();
    Q_INVOKABLE void removeOffline(const QString& id);
    Q_INVOKABLE void refreshLocalFiles();
    Q_INVOKABLE void upload(const QString& filename);
    Q_INVOKABLE void makeFolder(const QString& name);
    Q_INVOKABLE void renameNode(const QString& id,const QString& name);
    Q_INVOKABLE void moveNode(const QString& id,const QString& target);
    Q_INVOKABLE void trashNode(const QString& id);
    Q_INVOKABLE void copyNode(const QString& id,const QString& target);
    Q_INVOKABLE void openView(const QString& kind,const QString& term);
    Q_INVOKABLE QString searchParameters(const QString& term,const QString& scope,const QString& nodes,
                                        int category,int days,int minimumMiB,int label,bool description) const;
    Q_INVOKABLE void locate(const QString& id);
    Q_INVOKABLE void favourite(const QString& id,bool value);
    Q_INVOKABLE void favouriteMany(const QStringList& ids,bool value);
    Q_INVOKABLE void restore(const QString& id,bool toRoot);
    Q_INVOKABLE void changeRubbish(const QStringList& ids,const QString& action);
    Q_INVOKABLE void emptyRubbish();
    Q_INVOKABLE void trashMany(const QStringList& ids);
    Q_INVOKABLE void renameCurrentFolder(const QString& folder,const QString& name);
    Q_INVOKABLE void trashCurrentFolder(const QString& folder);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshAfterReconnect();
    Q_INVOKABLE void cycleSort();
    Q_INVOKABLE void pick(const QString& id,bool copy);
    Q_INVOKABLE void pickMany(const QStringList& ids,bool copy);
    Q_INVOKABLE void paste(int collision=0,const QString& name=QString());
    Q_INVOKABLE void dropPick();
    Q_INVOKABLE void setSort(const QString& order);
    bool canCancelTransfer() const { return active() && transferring() && !syncing() && !cancelRequested_; }
    bool canPauseFileTransfer() const{return canCancelTransfer()&&(expected_==DownloadReply||expected_==UploadReply);}
    bool filePauseRequested() const{return filePauseRequested_;}
    Q_INVOKABLE void toggleFilePause();
    Q_INVOKABLE void cancelTransfer();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void root();
    Q_INVOKABLE void folder(const QString& id);
    Q_INVOKABLE void up();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void previousBrowserWindow();
    Q_INVOKABLE void next();
    Q_INVOKABLE void scrollBrowser(bool forward,const QStringList& selected);
    Q_INVOKABLE QVariantList selectedBrowserEntries(const QStringList& ids) const;
    Q_INVOKABLE void copyReport();
    QVariantMap aboutInfo() const;
    Q_INVOKABLE bool copySupportReport() const;
    bool appPasscodeEnabled() const;
    bool appLocked() const { return appLocked_; }
    QString appPasscodeMessage() const { return appPasscodeMessage_; }
    Q_INVOKABLE bool changeAppPasscode(const QString& previous,const QString& replacement);
    Q_INVOKABLE bool unlockApp(const QString& passcode);
signals:
    void batchItemsCompleted(const QString& folderId,const QString& mode,const QString& term,
                             const QStringList& completed,const QString& message);
    void currentFolderTrashed(const QString& folderId,const QString& parentId);
    void fileRequestSettingsReady(const QVariantMap& settings);
    void protectedContentClosed();
    void changed();
    void clearInput();
    void progressChanged();
    void shareLocalFile(const QString& path);
    void sharedUploadReviewRequested();
    void publicLinkReady(const QString& link,const QString& itemId);
    void sharedMoveReady(const QString& root);
    void filePreviewReady(const QUrl& image,const QString& text,const QString& name,
                          const QString& copyId,const QString& itemId,int ticket);
    void nativePreviewReady(const QUrl& source,const QString& kind,const QString& name,
                            const QString& copyId,const QString& itemId,int ticket);
    void previewCleared();
    void previewEditSaved(int ticket);
    void photoEditRendered(int ticket, bool ok);
    void thumbnailsChanged();
    void accountSelectionChanged();
    void versionRestored();
    void publicImportFinished();
    void publicPreviewReady(const QString& destinationName);
    void offlineExported(const QString& objectId, const QString& filename);
private slots:
    void screenState(const QString& value);
    void touchLockState(const QString& value);
    void chargerState(const QString& value);
private:
    void advanceUnattended();
    void checkUnattended();
    void finishUnattended(bool ok);
    bool backgroundSyncMode() const{return mode_ == Mode::BackgroundSync;}
    enum Phase{Idle,Starting,Ready,Mfa,Active};
    enum Expected{None,ReadyReply,LoginReply,PageReply,LogoutReply,DownloadReply,UploadReply,FolderReply,ManageReply,AccountReply,SessionReply,LinkReply,ThumbnailReply,SyncPageReply,SyncWriteReply,CloudReply,QueuedUploadReply,MediaOpenReply,MediaReadReply,SwitchReply,FileRequestReply,VaultOpenReply,VaultReadReply,TransferBatchReply,FileRequestCatalogReply,AccountAccessReply,QueueUploadCheckReply};
    bool handleAccountAccessReply(bool exited);
    bool backgroundCommand(Expected expected) const;
    bool foreground()const;
    bool verifyAppPasscode(const QString& passcode);
    void lockApp();
    bool canRunBackgroundSync() const;
    bool syncAllowed() const;
    bool canStartSync() const;
    void scheduledSync();
    void syncPairNextFolder();
    bool startFolderCopy(const QString& directory,bool upload);
    bool saveFolderCopyRoot(const QString& cloud);
    bool guardFolderUpload(QByteArray& frame);
    bool admitFolderUpload();
    void continueFolderCopy(bool automatic,bool allowRetry=false);
    void reconnectFolderCopy();
    bool handleFolderUploadCheck(bool exited);
    void syncPairNextItem();
    void syncPairBrowse(int offset);
    void syncPairReadPage();
    void syncPairDownloaded(bool success);
    void rememberConflictCandidate();
    void finishSyncComparison(bool success);
    bool handleSyncReply(bool exited);
    void syncPairWrite(const QString& resultId);
    void advanceDeviceUpload();
    void stopDeviceUpload();
    QString downloadDestination() const;
    void endFolderSync(const QString& message,bool restorePage=true);
    bool savePairRule(const QString& id,const QJsonObject& rule);
    void restoreSyncView();
    void finishAccountSwitch(const QString& profile);
    enum class AccountQuery { InitialIdentity, VerifyIdentity, Details };
    void requestAccount(AccountQuery query);
    void pollAccountDetails();
    bool handleAccountReply(bool exited);
    void resumeRemembered(const QByteArray& token);
    void openSavedVault(const QString& slot,const QByteArray& key);
    void storageDiagnostic(const QString& marker);
    void startReconnectTrace();
    void traceReconnect(const QString& marker);
    void finishReconnectTrace();
    bool readReconnectProgress();
    bool readReconnectTiming();
    void finishReconnect(bool ready);
    void watchReconnectCatchUp();
    void reconnectTreeCurrent(const QString& path);
    void clearRememberedTree();
    QFile reconnectTrace_;
    QTimer nodeCacheTimer_;
    QTimer rememberedTreeTimer_;
    QFileSystemWatcher reconnectWatcher_;
    QElapsedTimer reconnectClock_;
    QElapsedTimer nodeCacheClock_;
    qint64 reconnectSecretsMs_ = 0;
    qint64 reconnectWorkerAt_ = 0;
    qint64 reconnectAccountAt_ = -1;
    qint64 reconnectFolderAt_ = -1;
    bool reconnectTimingReceived_ = false;
    bool savedTreeLoading_ = false;
    bool reconnectRootPending_ = false;
    bool reconnectRefreshPending_ = false;
    bool bypassNodeCache_ = false;
    bool nodeCacheRestoring_ = false;
    QByteArray nodeCacheContext_;
    QString nodeCacheAccount_;
    bool nodeCacheRestored_ = false;
    std::unique_ptr<QTemporaryDir> rememberedTree_;
    QByteArray rememberedTreeToken_;
    QString rememberedTreeAccount_;
    bool protectSavedMemory();
    bool recordTransfer(bool download,bool success,const QString& result,const QJsonArray* jobs=nullptr);
    bool openDownload(const QString& name);
    void restoreSaved(bool interactive);
    bool prepareCache(std::unique_ptr<QTemporaryDir> tree);
    void armWithTree(std::unique_ptr<QTemporaryDir> tree);
    void launchWorker();
    void pollNodeCache();
    void writeTransferLimits();
    void setupLifecycle();
    void expireBackground(const QString& reason);
    void resumeForeground();
    void cancelProfileCleanup();
    void finishProfileCleanup();
    void startDownload(const QString& id,bool openAfter,bool shareAfter=false,
                       const QString& folder=QString(),const QString& name=QString(),bool resume=false);
    bool handleSharingReply(bool exited);
    QJsonObject localFileRequests() const;
    bool saveLocalFileRequests(const QJsonObject& requests);
    bool handleFileRequestReply(bool exited);
    void actOnFileRequest(const QString& folder,const QString& action);
    bool handleMediaReply(bool exited);
    void pumpMedia();
    bool handleCloudReply(bool exited);
    bool handleQueuedUploadReply(bool exited);
    bool handleUploadAdmission(bool exited);
    bool saveTransferQueue(const QJsonArray& jobs);
    void advanceTransferQueue();
    bool transferNetworkReady() const;
    void reconnectTransferQueue();
    void startTransferQueue(bool automatic);
    bool endTransferQueue(bool waiting);
    bool setQueueReconnect(bool waiting);
    void retrySavedDownload();
    bool deferSavedDownload();
    QVariantMap deferredDownload() const;
    bool clearDeferredDownload();
    QVariantMap savedDownloadRetry_;
    QVariantMap activeSavedDownload_;
    QString queueReconnectAccount_;
    bool queueReconnectAttempted_=false;
    bool transferNetworkInterrupted_=false;
    void finishQueuedTransfer(bool success, const QString& result);
    void postNotification(const QString& message);
    void pollAccountAlerts();
    QByteArray prepareLargeUpload(const QString& source,const QString& folder,const QString& name,
                                  quint64 bytes,const QString& stamp=QString(),const QString& replacing=QString(),
                                  bool resume=false);
    QByteArray uploadProgressId(const QJsonObject& job)const;
    bool loadUploadProgress(const QJsonObject& job);
    bool loadUploadCheckpoint(const QByteArray& id,int slot);
    void keepUploadCheckpoint(const QByteArray& id,int slot);
    void finishUploadProgress(bool success);
    void keepUploadProgress();
    QString downloadCheckpoint(const QString& directory,const QString& id,const QString& name,quint64 bytes) const;
    QString openDownloadCheckpoint(const QString& directory,const QString& id,const QString& name,quint64 bytes) const;
    void discardCheckpoint(const QString& stage);
    bool prepareResumableDownload(const QString& directory,const QString& id,const QString& name,quint64 bytes);
    bool prepareLargeDownload(const QString& directory,quint64 bytes);
    bool clearUploadSnapshot();
    void uploadFrom(const QString& directory,const QString& filename,const QString& uploadName);
    void continueSharedFiles();
    void setSharedUploadMessage(const QString& message);
    void restoreUploadBatch();
    bool persistUploadBatch();
    void fetchNextThumbnail();
    void clearPreviews();
    void clearFilePreview();
    void setPreviewEdit(const QUrl& photo, const QString& name, const QString& node, const QString& account);
    bool hasPreviewEdit(int ticket) const;
    bool openOfflinePreview(const QString& id, const QString& file, bool openWith);
    void previewCloudFor(const QString& id, int owner, bool openWith);
    bool openSystemPreview(const QString& source, const QString& name, quint64 bytes);
    void clearSystemPreview();
    void clearStaleSystemPreviews() const;
    int nextPreviewTicket();
    bool downloadItem(const QVariantMap& item,bool openAfter,const QString& folder=QString(),
                      const QString& name=QString(),bool resume=false);
    std::unique_ptr<QTemporaryDir> privateRamDirectory(qint64 minimumBytes = 0) const;
    struct OfflineJob {
        struct Folder { QString id; QStringList path; };
        OfflineVault::Copy copy;
        QString returnFolder;
        QString returnView;
        QString returnTerm;
        int returnOffset=0;
        QQueue<Folder> pending;
        QSet<QString> seenFolders,seenFiles;
        Folder current;
        QList<QVariantMap> entries;
        int offset=0,total=-1;
        quint64 remaining=0;
        quint64 streamOffset=0;
        std::unique_ptr<OfflineVault::Writer> writer;
        bool singleFound=false;
    };
    void startOffline(OfflineVault::Copy copy);
    void exportOfflineFile(const QString& id,const QString& file,bool share,bool openAfter=false);
    void offlineNext();
    void offlinePage();
    void offlineDownload(bool complete);
    bool handleVaultReply(bool exited);
    void readVaultChunk();
    void endOffline(const QString& message,bool committed=false,bool restorePage=true);
    void requestFolder(const QString& id,int offset,const QStringList* selected=nullptr);
    void submitPendingLogin();
    void append(const QString& status,bool show=true);
    void notify(const QString& report,const QString& notice);
    void stop(const QString& reason,bool revoked=false,bool retained=false);
    void send(QByteArray& data,Expected expected,int deadline);
    void receive(QProcess* process,bool exited=false);
    bool prepareProgress(quint64 bytes);
    void finishCloudPreview(bool complete,bool cancelled);
    void pollProgress(bool pauseChanged = false);
    void readProgressDisplay();
    void clearProgress();
    void manage(QByteArray command,const QString& action);
    void list(const QString& id,int offset);
    void requestView(const QString& kind,const QString& term,int offset,const QStringList* selected=nullptr);
    void sendBrowserPage(QByteArray frame,int timeout,const QStringList* selected);
    void extraManagement(QByteArray command,const QString& action,int deadline,const QStringList& items={});
    bool displayed(const QString& id)const;
    bool acceptPage();
    const Mode mode_;
    UiPreferences& prefs_;
    void rebuildSyncWatches(const QJsonObject& rules);
    void noteLocalSyncChange(const QString& path);
    void noteRemoteSyncChange();
    void clearSyncWatches();
    QFileSystemWatcher syncWatcher_;
    QTimer syncChangeTimer_, remoteSyncTimer_;
    QElapsedTimer syncChangeClock_;
    QHash<QString,QSet<QString>> syncWatchCandidates_,syncWatchRules_;
    QHash<QString,qint64> dueLocalChanges_;
    QTimer journalRetry_,unattendedTimer_;
    QElapsedTimer unattendedClock_;
    QFileSystemWatcher unattendedRemoteWatcher_;
    bool unattendedWatch_=false, unattendedWatchesReady_=false;
    bool unattendedAuthorized_=false,unattendedEnding_=false,unattendedReady_=false;
    bool unattendedMayRun() const;
    qint64 unattendedNextAlerts_=0;
    int unattendedCompleted_=0;
    QTimer syncTimer_, offlineMoveTimer_;
    int offlineMoveLimit_ = 0;
#ifndef QT_NO_BEARERMANAGEMENT
    QNetworkConfigurationManager networkConfigurations_;
#endif
    bool wifiAvailable() const;
    bool scheduledSyncRunning_ = false;
    std::unique_ptr<FolderSync> folderSync_;
    bool folderCopyReconnectAttempted_=false;
    QStringList syncConflicts_;
    QVariantList resolvableConflicts_;
    QVariantMap pendingResolution_;
    bool syncViewNeedsRestore_ = false;
    bool syncPauseRequested_ = false;
    bool displayKnown_ = false, lockKnown_ = false;
    RememberedSession remembered_;
    DeviceCodeRequest* profileCleanup_ = nullptr;
    QTimer profileCleanupResumeDeadline_;
    QString cleanupProfile_;
    bool cleanupCopies_ = false, cleanupVerified_ = false;
    OfflineVault offline_{OfflineVault::storageReserve};
    std::unique_ptr<OfflineJob> offlineJob_;
    QQueue<OfflineVault::Copy> offlineSelection_;
    QString accountIdentity_, storageStatus_;
    bool restoringSaved_ = false, usingSavedSession_ = false;
    QVariantList fileVersions_;
    bool queueRunning_ = false, queuedTransfer_ = false, queuePause_ = false;
    int queueAttemptsRemaining_ = 0;
    bool startTransferBatch(const QJsonArray& jobs);
    bool handleTransferBatchReply(bool exited);
    bool handleQueueUploadCheck(bool exited);
    std::vector<std::unique_ptr<QTemporaryDir>> queueBatchStages_;
    QStringList queueBatchPaths_;
    QVector<QByteArray> queueBatchUploadIds_;
    QStringList queueAdmissionStamps_;
    bool guardedFolderUpload_=false;
    bool queueBatchUpload_=false;
    QString versionFile_, cloudAction_, folderAccessId_;
    int versionPage_=0, accessPage_=0;
    bool moreVersions_=false, moreAccessMembers_=false;
    QVariantList albums_;
    QVariantMap publicPreview_,accountActivity_,contactSecurity_;
    QString contactSecurityId_;
    QVariantList deviceBackups_;
    int deviceBackupPage_=0;
    bool deviceBackupsMore_=false;
    int accountTwoFactor_=-1;
    QString accountTwoFactorSeed_;
    QString activityKind_;
    bool alertBaseline_ = false;
    quint64 latestAlertTime_ = 0;
    QSet<QString> latestAlertIds_;
    int activityOffset_=0;
    QString publicDestination_,requestedPublicFolder_;
    int requestedPublicOffset_=0;
    QString incomingAccess_;
    int albumOffset_=0,albumTotal_=0,requestedAlbumOffset_=0;
    QVariantList folderAccess_;
    QString nodeInfoId_;
    QVariantMap nodeInfo_;
    bool nodeInfoUpdateRefused_=false;
    bool folderAccessReady_=false;
    QHash<QString,qint64> offlineAttempts_;
    QVariantMap accountInfo_;
    QTimer accountDetailsTimer_;
    QVariantList transferHistory_;
    QString transferName_, transferSource_;
    QString fileRequestAction_,fileRequestFolder_,fileRequestPage_,fileRequestTitle_,fileRequestFolderName_;
    QJsonObject transientFileRequests_;
    bool handleFileRequestCatalogReply(bool exited);
    QString fileRequestUpload(const QString& page)const;
    QString requestCatalogAction_,requestCatalogPage_,requestCatalogUpload_;
    QMap<QString,QString> requestCatalog_;
    QMap<QString,QString> requestCatalogTitles_;
    QVariantList accountSessions_;
    bool switchingAccount_=false,revokingForSwitch_=false;
    QString nextAccount_;
    AccountQuery accountQuery_=AccountQuery::Details;
    bool initialFolderOpened_=false, accountDetailsPending_=false;
    bool silentRestoreAttempted_=false;
    QProcess* process_=nullptr;
    std::unique_ptr<MediaStream> mediaStream_;
    QTimer mediaTimer_;
    QString mediaId_,mediaName_,mediaKind_;
    quint64 mediaBytes_=0,mediaRequested_=0;
    QString resumedDownloadStage_;
    QByteArray uploadProgressId_;
    std::unique_ptr<QTemporaryDir> cache_,savedDownloadStage_,savedUploadStage_;
    QTimer deadline_,progressTimer_,backgroundTimer_;
    QElapsedTimer appPasscodeClock_;
    QString appPasscodeMessage_;
    bool appLocked_=false;
    qint64 backgroundSince_=-1;
    bool screenOff_=false,touchLocked_=false,chargerOn_=false;
    unsigned displayRevision_=0,lockRevision_=0,chargerRevision_=0;
    QByteArray pendingLogin_;
    bool rememberAfterLogin_ = false;
    QString accessAction_;
    QVariantList megaPlans_;
    bool openAfterDownload_=false;
    bool cancelRequested_=false;
    bool shareAfterDownload_=false;
    QStringList deviceUploadPaths_;
    QString deviceUploadDestination_;
    bool sharedUpload_=false;
    bool shareIntakeSeen_=false;
    QString sharedDestination_, queuedUploadFolder_, queuedUploadLabel_;
    QString sharedUploadMessage_;
    QStringList sharedPaths_,thumbnailCandidates_;
    std::unique_ptr<QTemporaryDir> sharedTextRam_;
    QString thumbnailId_;
    QString linkItem_;
    bool albumLinkChange_=false;
    QHash<QString,QUrl> thumbnails_;
    QSet<QString> thumbnailAttempts_;
    std::unique_ptr<QTemporaryDir> previewRam_;
    std::unique_ptr<QTemporaryDir> comparisonRam_;
    QVariantMap syncComparison_;
    quint64 comparisonBytes_=0;
    QString comparisonName_;
    bool comparisonPending_=false;
    QUrl nativePreviewSource_;
    struct PreviewEdit {
        QUrl photo;
        QString name, node, account, output;
        bool exportingPdf = false;
        std::shared_ptr<std::atomic_bool> cancelled;
    };
    PreviewEdit previewEdit_;
    int previewEditUpload_ = 0;
    std::unique_ptr<QTemporaryDir> galleryScratch_;
    QString previewNode_;
    int previewTicket_ = 0, previewCounter_ = 0, previewOwner_ = 0;
    bool previewAfterDownload_ = false, openWithAfterDownload_ = false;
    std::unique_ptr<QTemporaryDir> systemPreview_;
    QTimer systemPreviewTimer_;
    bool handedOffPreview_ = false;
    QTimer thumbnailTimer_;
    quint64 transferTotal_=0,transferBytes_=0;
    int transferPercent_=-1;
    QString transferDetail_;
    bool filePauseRequested_=false,copyingUpload_=false;
    Phase phase_=Idle;
    Expected expected_=None;
    bool started_=false,submitted_=false;
    QString status_,title_,id_,parent_,requested_,downloadName_,downloadFolder_,managementAction_;
    QStringList managementBatchItems_;
    QString viewMode_,viewTerm_,requestedView_,requestedTerm_,sort_=QStringLiteral("NAME");
    QString rootFolderId_;
    QString folderPreferenceKey(const QString& folder) const;
    QString pickLabel_,pickFolder_,nextPickLabel_,nextPickFolder_;
    QString sharedMoveId_,sharedMoveFolder_;
    QVariantMap pickSingle_,nextPickSingle_;
    QStringList pickIds_,nextPickIds_;
    bool pickCopy_=false,nextPickCopy_=false;
    quint64 downloadBytes_=0;
    QStringList log_,localFiles_,storageLog_;
    QByteArray output_;
    QVariantList entries_;
    QVariantList browserEntries_;
    QMap<int,QVariantList> browserRows_;
    QVariantList browserSelection_;
    bool requestedScroll_=false;
    int browserStart_=0,browserPages_=0;
    int offset_=0,total_=0,requestedOffset_=0;
};
