#include "devicefolders.h"
#include "liveaccount.h"
#include "ramworkspace.h"
#ifdef STORAGEM_STORE
#include "closedsync.h"
#endif
#include <QtEndian>
#include <algorithm>
#include "mediastream.h"
#include "officereader.h"
#include "../sdk/worker/media_wire.h"
#include "../sdk/worker/transfer_batch.h"
#include "../sdk/worker/upload_checkpoint.h"
#include "../sdk/worker/mirror_wire.h"
#include "../sdk/worker/file_requests.h"
#include "../sdk/worker/session_list.h"
#include "foldersync.h"
#include "../sdk/worker/sync_decision.h"
#include "uipreferences.h"
#include <QCryptographicHash>
#include <QRegExp>
#include <QRegularExpression>
#include <QSaveFile>
#include <cerrno>
#include <fcntl.h>
#include "workerreply.h"
#include "session_lifecycle.h"
#include "../sdk/worker/account_wire.h"
#include "../sdk/worker/account_access.h"
#include <QLocale>
#include <QLibraryInfo>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDesktopServices>
#include <QUrl>
#include <QUuid>
#include "../sdk/drive/download.h"
#include "../sdk/drive/upload.h"
#include "../sdk/drive/views.h"
#include "../sdk/drive/progress.h"
#include <QDirIterator>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QStorageInfo>
#include <QGuiApplication>
#include <QCoreApplication>
#include <QClipboard>
#include <QImageReader>
#include <QImageWriter>
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <QTransform>
#include <QBuffer>
#include <QTextCodec>
#include <QJsonArray>
#include <QJsonDocument>
#include "../sdk/worker/sharing.h"
#include "../sdk/worker/cloud_actions.h"
#include "../sdk/worker/device_centre.h"
#include "../sdk/worker/plans.h"
#include <QDateTime>
#include <QProcessEnvironment>
#include <limits>
#include <sodium.h>
#include <linux/magic.h>
#include <linux/fs.h>
#include <sys/syscall.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <time.h>
#include <unistd.h>
namespace {
bool approvedDeviceDirectory(const QString& directory);
QString removableRoot();
QString syncRoot(const QJsonObject& rule);
QByteArray fileHash(const QString& path,QString* stamp=nullptr);
bool readableRemovableFile(const QString& path);
QString readableDeviceFile(const QString& path);
bool canPreviewLocalFile(const QString& name, quint64 bytes);
void wipe(QByteArray& data){data.detach();volatile char* p=data.data();for(int i=0;i<data.size();++i)p[i]=0;data.clear();}
bool valid(const QByteArray& data,int limit){return !data.isEmpty()&&data.size()<=limit&&!data.contains('\0');}
QString displayName(const std::string& raw){
    QString value=QString::fromUtf8(raw.data(),int(raw.size()));
    for(int i=0;i<value.size();++i){auto c=value.at(i).category();if(c==QChar::Other_Control||c==QChar::Other_Format||c==QChar::Separator_Line||c==QChar::Separator_Paragraph)value[i]=QChar(0xfffd);}return value;
}
bool safeName(const QString& name){
    auto raw=name.toUtf8().toStdString();
    return mf::upload::name(raw)&&displayName(raw)==name&&mf::upload::name(QFile::encodeName(name).toStdString());
}
QString largeUploadStamp(const QString& path,quint64 bytes)
{
    const auto native=QFile::encodeName(path);
    const int fd=open(native.constData(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    struct stat identity{};
    const auto valid=mf::upload::sourceFile(fd,identity,mf::download::maxSavedBytes)&&
        quint64(identity.st_size)==bytes;
    if(fd>=0)close(fd);
    return valid?QString::fromStdString(mf::upload::sourceStamp(identity)):QString();
}
mf::download::Save publishLargeDownload(const QString& stage,const QString& directory,
                                       const QString& name,quint64 bytes)
{
    if(!approvedDeviceDirectory(directory))return mf::download::Save::Error;
    return mf::download::publishSaved(QFile::encodeName(directory).toStdString(),
        QFile::encodeName(QFileInfo(stage).fileName()).toStdString(),
        QFile::encodeName(name).toStdString(),bytes);
}
mf::download::Save publishDownload(const QString& source, const QString& directory,
                                   QString& name, quint64 bytes, bool unique)
{
    const auto nativeSource = QFile::encodeName(source).toStdString();
    const auto nativeDirectory = QFile::encodeName(directory).toStdString();
    const QFileInfo original(name);
    const auto suffix = original.suffix();
    const auto extension = suffix.isEmpty() ? QString() : QLatin1Char('.') + suffix;
    for (int attempt = 1; attempt <= (unique ? 20 : 1); ++attempt) {
        const auto candidate = attempt == 1 ? name : original.completeBaseName() +
            QStringLiteral(" (%1)").arg(attempt) + extension;
        if (!safeName(candidate)) return mf::download::Save::Error;
        const auto saved = mf::download::publish(nativeSource,nativeDirectory,
            QFile::encodeName(candidate).toStdString(),bytes);
        if (saved == mf::download::Save::Complete) name = candidate;
        if (saved != mf::download::Save::Exists) return saved;
    }
    return mf::download::Save::Exists;
}

}
LiveAccount::LiveAccount(UiPreferences& prefs, Mode mode, QObject* parent)
    : QObject(parent), mode_(mode), prefs_(prefs),
      remembered_(nullptr, mode == Mode::BackgroundSync)
{
    appLocked_=!backgroundSyncMode()&&appPasscodeEnabled();
    journalRetry_.setSingleShot(true);
    connect(&journalRetry_,&QTimer::timeout,this,[this]{restoreSilently();});
    syncTimer_.setInterval(30000);
    connect(&syncTimer_, &QTimer::timeout, this, &LiveAccount::scheduledSync);
    if(!backgroundSyncMode()){
        connect(&syncTimer_, &QTimer::timeout, this, &LiveAccount::pollAccountAlerts);
        syncTimer_.start();
    }
    syncChangeClock_.start();
    syncChangeTimer_.setSingleShot(true);
    connect(&syncChangeTimer_,&QTimer::timeout,this,[this]{
        if(backgroundSyncMode())advanceUnattended();
        else scheduledSync();
    });
    remoteSyncTimer_.setInterval(4000);
    connect(&remoteSyncTimer_,&QTimer::timeout,this,&LiveAccount::noteRemoteSyncChange);
    connect(&reconnectWatcher_, &QFileSystemWatcher::directoryChanged,
            this, &LiveAccount::reconnectTreeCurrent);
    nodeCacheTimer_.setInterval(25);
    connect(&nodeCacheTimer_, &QTimer::timeout, this, &LiveAccount::pollNodeCache);
    rememberedTreeTimer_.setSingleShot(true);
    connect(&rememberedTreeTimer_, &QTimer::timeout, this, &LiveAccount::clearRememberedTree);
    accountDetailsTimer_.setSingleShot(true);
    connect(&accountDetailsTimer_, &QTimer::timeout, this, &LiveAccount::pollAccountDetails);
    connect(&syncWatcher_,&QFileSystemWatcher::directoryChanged,this,&LiveAccount::noteLocalSyncChange);
    connect(&syncWatcher_,&QFileSystemWatcher::fileChanged,this,&LiveAccount::noteLocalSyncChange);
    deadline_.setSingleShot(true);
    thumbnailTimer_.setInterval(600);
    connect(&thumbnailTimer_, &QTimer::timeout, this, &LiveAccount::fetchNextThumbnail);
    mediaTimer_.setInterval(40);
    connect(&mediaTimer_,&QTimer::timeout,this,&LiveAccount::pumpMedia);
    progressTimer_.setInterval(400);
    connect(&progressTimer_, &QTimer::timeout, this, [this]{ pollProgress(); });
    connect(&deadline_, &QTimer::timeout, this, [this] {
        if (savedTreeLoading_) stop(tr("Loading your MEGA file tree timed out. Try again."), false, true);
        else stop(tr("Worker deadline exceeded."));
    });
    connect(&remembered_,&RememberedSession::changed,this,&LiveAccount::changed);
    connect(&remembered_, &RememberedSession::changed, this, [this] {
        if (rememberedTreeAccount_.isEmpty() || remembered_.busy()) return;
        // Secrets can finish one request and queue its continuation in the same turn.
        QTimer::singleShot(0, this, [this] {
            if (!remembered_.busy()) clearRememberedTree();
        });
    });
    connect(&remembered_,&RememberedSession::diagnostic,this,&LiveAccount::storageDiagnostic);
    connect(&remembered_,&RememberedSession::restored,this,&LiveAccount::resumeRemembered,Qt::DirectConnection);
    connect(&remembered_,&RememberedSession::vaultKey,this,&LiveAccount::openSavedVault,Qt::DirectConnection);
    connect(&prefs_,&UiPreferences::changed,this,[this]{
        writeTransferLimits();
#ifdef STORAGEM_STORE
        if (!backgroundSyncMode() && !prefs_.automaticSync() && unattendedSync()) {
            closedSync::disable();
            emit changed();
        }
#endif
        if(!prefs_.automaticSync())clearSyncWatches();
        if(prefs_.automaticSync()&&sessionActive()&&!backgroundSyncMode())remoteSyncTimer_.start();
        else remoteSyncTimer_.stop();
    });
    if (!backgroundSyncMode()) {
        const auto recover=[this]{
            if(!transferNetworkReady()){
                folderCopyReconnectAttempted_=queueReconnectAttempted_=false;
                transferNetworkInterrupted_=transferring();
                return;
            }
            if(transferNetworkInterrupted_&&transferring()&&cache_)
                mf::progress::marker(mf::progress::path(QFile::encodeName(cache_->path()).toStdString(),
                                                       mf::progress::reconnect),true);
            transferNetworkInterrupted_=false;
            reconnectTransferQueue();
            retrySavedDownload();
            reconnectFolderCopy();
        };
#ifndef QT_NO_BEARERMANAGEMENT
        connect(&networkConfigurations_,&QNetworkConfigurationManager::onlineStateChanged,this,[recover](bool){recover();});
        connect(&networkConfigurations_,&QNetworkConfigurationManager::configurationChanged,this,
            [recover](const QNetworkConfiguration&){recover();});
#endif
        connect(&syncTimer_,&QTimer::timeout,this,recover);
    }
    connect(&offlineMoveTimer_, &QTimer::timeout, this, [this] {
        const auto result = offline_.finishMove();
        if (result == OfflineVault::MoveResult::Running) return;
        offlineMoveTimer_.stop();
        if (result == OfflineVault::MoveResult::Moved) {
            const auto storage = offlineStorage();
            for (const auto& row : storage.value("drives").toList()) {
                const auto drive = row.toMap();
                if (drive.value("current").toBool()) {
                    setOfflineLimitMiB(qBound(storage.value("minimum").toInt(), offlineMoveLimit_,
                                              drive.value("maximum").toInt()));
                    break;
                }
            }
            append(tr("Moved."));
        } else {
            append(tr("Could not move the offline vault."));
        }
    });
    profileCleanupResumeDeadline_.setSingleShot(true);
    connect(&profileCleanupResumeDeadline_, &QTimer::timeout, this, [this] {
        cancelProfileCleanup();
        append(tr("Profile cleanup interrupted."));
    });
    systemPreviewTimer_.setSingleShot(true);
    connect(&systemPreviewTimer_, &QTimer::timeout, this, &LiveAccount::clearSystemPreview);
    if (!backgroundSyncMode()) clearStaleSystemPreviews();
    setupLifecycle();
}
LiveAccount::~LiveAccount(){
    clearRememberedTree();
    nodeCacheTimer_.stop();
    offline_.cancelNodeCache();
    const bool closeUnsavedSession = !backgroundSyncMode() && sessionActive() && !busy() &&
        !usingSavedSession_ && !restoringSaved_;
    if(folderSync_){
        folderSync_->interrupted=true;
        endFolderSync(QString(),false);
    }
    wipe(pendingLogin_);
    if(process_){
        process_->disconnect(this);
        if(closeUnsavedSession && process_->state() == QProcess::Running){
            // End only the password session owned by this worker on a normal close.
            process_->write("REVOKE\n");
            process_->closeWriteChannel();
            process_->waitForFinished(1500);
        }
        if(process_->state() != QProcess::NotRunning){
            process_->kill();
            process_->waitForFinished(1500);
        }
        delete process_;
    }
    keepUploadProgress();
}
bool LiveAccount::foreground()const{return !backgroundSyncMode()&&!appLocked_&&getuid()!=0&&getuid()==geteuid()&&getgid()==getegid()&&QGuiApplication::applicationState()==Qt::ApplicationActive;}
void LiveAccount::append(const QString& s,bool show){if(show)status_=s;log_.append(QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm:ss'Z' "))+s);while(log_.size()>50)log_.removeFirst();emit changed();}
void LiveAccount::notify(const QString& report,const QString& notice){status_=notice;append(report,false);}
std::unique_ptr<QTemporaryDir> LiveAccount::privateRamDirectory(qint64 minimumBytes) const{
    return mf::ram::workspace(QStringLiteral("drivefish-live"), minimumBytes);
}
bool LiveAccount::prepareCache(std::unique_ptr<QTemporaryDir> tree){
    nodeCacheRestored_ = bool(tree);
    const auto restoreSpace = bypassNodeCache_ || nodeCacheContext_.isEmpty() ? 0 : offline_.nodeCacheRestoreSpace();
    cache_ = tree ? std::move(tree) : privateRamDirectory(restoreSpace);
    if (!cache_ && restoreSpace > 0) cache_ = privateRamDirectory();
    writeTransferLimits();
    return bool(cache_);
}
void LiveAccount::writeTransferLimits()
{
    if(!cache_)return;
    const auto path=QDir(cache_->path()).filePath(QString::fromLatin1(mf::progress::limits));
    const auto values=QByteArray::number(prefs_.downloadLimitKiB())+' '+
        QByteArray::number(prefs_.uploadLimitKiB())+'\n';
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if(!file.open(QIODevice::WriteOnly)||!file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)||
       file.write(values)!=values.size()||!file.commit())
        append(tr("Could not apply transfer speed settings."));
}
void LiveAccount::arm(){
    armWithTree({});
}
void LiveAccount::armWithTree(std::unique_ptr<QTemporaryDir> tree){
    if(process_)return;
    if(!foreground()&&!unattendedAuthorized_){append(tr("Open Newuser Storage M"));return;}
    rlimit core{0,0};
    if(setrlimit(RLIMIT_CORE,&core)){const int code=errno;append(tr("Cannot disable core dumps (errno %1). No login attempted.").arg(code));return;}
    if(prctl(PR_SET_DUMPABLE,0,0,0,0)){const int code=errno;append(tr("Cannot protect process memory (errno %1). No login attempted.").arg(code));return;}
    if(!prepareCache(std::move(tree))){append(tr("No private writable RAM-backed cache available. No login attempted."));return;}
    auto* p=new QProcess(this);process_=p;phase_=Starting;expected_=ReadyReply;started_=submitted_=false;output_.clear();
    QProcessEnvironment env;env.insert(QStringLiteral("PATH"),QStringLiteral("/usr/bin:/bin"));env.insert(QStringLiteral("LC_ALL"),QStringLiteral("C"));p->setProcessEnvironment(env);p->setWorkingDirectory(cache_->path());p->setStandardErrorFile(QStringLiteral("/dev/null"));
    connect(p,&QProcess::started,this,[this,p]{if(process_==p){started_=true;receive(p);}});
    connect(p,&QProcess::readyReadStandardOutput,this,[this,p]{receive(p);});
    connect(p,static_cast<void(QProcess::*)(QProcess::ProcessError)>(&QProcess::error),this,[this,p](QProcess::ProcessError error){if(process_==p)stop(tr("Worker process error %1.").arg(int(error)));});
    connect(p,static_cast<void(QProcess::*)(int,QProcess::ExitStatus)>(&QProcess::finished),this,
            [this,p](int code,QProcess::ExitStatus exitStatus){
        if (process_ != p) return;
        if (code == 0 && exitStatus == QProcess::NormalExit &&
            (expected_ == LogoutReply || expected_ == SessionReply || expected_ == SwitchReply)) {
            receive(p,true);
            return;
        }
        if (restoringSaved_ && expected_ == LoginReply && p->bytesAvailable() > 0)
            receive(p);
        if (process_ == p)
            stop(tr("Worker exited (code %1, status %2).").arg(code).arg(int(exitStatus)));
    });
    if (nodeCacheRestored_) {
        traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_RESTORE_MS 0 STAGED 1 HANDOFF"));
        storageDiagnostic(QStringLiteral("DRIVEFISH_NODE_CACHE_HANDOFF_STAGED"));
        launchWorker();
        return;
    }
    if (!bypassNodeCache_ && !nodeCacheContext_.isEmpty() &&
        offline_.startNodeCache(OfflineVault::NodeCacheTask::Restore, cache_->path(), nodeCacheContext_)) {
        nodeCacheRestoring_ = true;
        nodeCacheClock_.start();
        nodeCacheTimer_.start();
        append(tr("Opening the cached file tree…"));
        return;
    }
    if (reconnectClock_.isValid())
        traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_RESTORE_MS 0 STAGED 0 %1").arg(
            QString::fromLatin1(bypassNodeCache_ ? "BYPASSED" :
                                nodeCacheContext_.isEmpty() ? "CONTEXT_UNAVAILABLE" : "TASK_UNAVAILABLE")));
    launchWorker();
}
void LiveAccount::launchWorker()
{
    if (!process_ || !cache_) return;
    auto* process = process_;
    if (reconnectClock_.isValid()) reconnectWorkerAt_ = reconnectClock_.elapsed();
    append(tr("Preparing secure connection…"));
    if (process_ != process) return;
    deadline_.start(15000);
    process->start(QStringLiteral("/usr/share/harbour-storagem/libexec/drivefish-live-worker"),
                   {QStringLiteral("--session"), cache_->path()}, QIODevice::ReadWrite);
}
void LiveAccount::send(QByteArray& data,Expected expected,int timeout){
    if(!process_||(!foreground()&&!backgroundCommand(expected)&&!(syncing()&&canRunBackgroundSync()))||!started_||expected_!=None||process_->state()!=QProcess::Running){wipe(data);stop(tr("Worker not ready."));return;}
    expected_=expected;output_.clear();deadline_.start(timeout);
    if(transferring())progressTimer_.start();
    const bool ok=process_->write(data)==data.size();wipe(data);if(!ok){stop(tr("Pipe write failed."));return;}emit changed();
}
void LiveAccount::login(const QString& email,const QString& password,bool usePassword,bool rememberSignIn){
    if(storageBusy()||(remembered_.hasRecord()&&!usePassword)){
        append(tr("Use Unlock saved sign-in or choose Sign in with password."));
        return;
    }
    storageStatus_.clear();
    if(!foreground()||screenOff_||touchLocked_||(!ready()&&!idle()))return;
    clearRememberedTree();
    QByteArray a=email.toUtf8(),b=password.toUtf8();
    if(!valid(a,1024)||!valid(b,4096)){wipe(a);wipe(b);emit clearInput();append(tr("Invalid or oversized login input."));return;}
    QByteArray ah=a.toHex(),bh=b.toHex();wipe(a);wipe(b);
    QByteArray frame;frame.reserve(8+ah.size()+bh.size());frame.append("LOGIN ").append(ah).append(' ').append(bh).append('\n');wipe(ah);wipe(bh);
    rememberAfterLogin_ = rememberSignIn && canRememberOnSignIn();
    if(idle()){
        pendingLogin_.swap(frame);wipe(frame);emit clearInput();arm();
        if(!process_){wipe(pendingLogin_);rememberAfterLogin_=false;}
    }else{submitted_=true;emit clearInput();send(frame,LoginReply,85000);}
}
void LiveAccount::confirmMfa(const QString& code){
    if(!mfa())return;
    QByteArray c=code.toUtf8();
    if(!valid(c,64)){wipe(c);emit clearInput();append(tr("Invalid MFA input."));return;}
    QByteArray hex=c.toHex();wipe(c);QByteArray frame;frame.reserve(5+hex.size());frame.append("MFA ").append(hex).append('\n');wipe(hex);emit clearInput();send(frame,LoginReply,85000);
}
void LiveAccount::download(const QString& id){startDownload(id,false);}
void LiveAccount::openFile(const QString& id){startDownload(id,true);}
void LiveAccount::downloadTo(const QString& id,const QString& folder,const QString& name,bool resume)
{
    if(!active()||busy()||viewMode_=="RUBBISH")return;
    if(!safeName(name)||(!folder.isEmpty()&&!approvedDeviceDirectory(folder))){
        append(tr("Choose an available device folder and a valid filename."));
        return;
    }
    startDownload(id,false,false,folder.isEmpty()?downloadDestination():folder,name,resume);
}
void LiveAccount::startDownload(const QString& id,bool openAfter,bool shareAfter,
                                const QString& folder,const QString& name,bool resume){
    if(!active()||busy()||viewMode_==QStringLiteral("RUBBISH"))return;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){
        append(tr("Connect to Wi-Fi to download this file."));
        return;
    }
    for(const auto& value:browserEntries_){
        const auto row=value.toMap();
        if(row.value(QStringLiteral("id")).toString()==id){
            if (resume && !openAfter && !shareAfter && !clearDeferredDownload()) {
                append(tr("Could not save the protected transfer queue."));
                return;
            }
            shareAfterDownload_ = shareAfter;
            const bool keep=resume||((openAfter||shareAfter||name.isEmpty())&&prefs_.resumeQueuedDownloads()&&
                                     row.value("bytes").toULongLong()>0);
            const auto destination=folder.isEmpty()&&!openAfter&&!shareAfter?downloadDestination():folder;
            if(!downloadItem(row,openAfter,destination,name,keep)){
                shareAfterDownload_ = false;
                append(tr("Could not prepare this download. Check the file, destination, and available space."));
            }
            return;
        }
    }
}
bool LiveAccount::downloadItem(const QVariantMap& row,bool openAfter,const QString& folder,const QString& saveName,bool resume)
{
    if(!cache_||row.value(QStringLiteral("directory")).toBool())return false;
    const auto id=row.value(QStringLiteral("id")).toString();
    const auto original=row.value(QStringLiteral("name")).toString();
    auto name=saveName.isEmpty()?original:saveName;
    const auto bytes=row.value(QStringLiteral("bytes")).toULongLong();
    if(!safeName(original)||!safeName(name)||bytes>mf::download::maxSavedBytes)return false;
    if (!folder.isEmpty() && !approvedDeviceDirectory(folder)) return false;
    QByteArray command;
    const bool large=bytes>mf::download::maxBytes;
    if(large||resume){
        const auto directory=folder.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::DownloadLocation):folder;
        if(!approvedDeviceDirectory(directory))return false;
        const QDir destination(directory);
        const QFileInfo originalName(name);
        const auto suffix=originalName.suffix();
        const auto extension=suffix.isEmpty()?QString():QLatin1Char('.')+suffix;
        const auto isTaken=[&](const QString& candidate){
            const QFileInfo target(destination.filePath(candidate));
            return target.exists()||target.isSymLink();
        };
        if(openAfter||shareAfterDownload_){
            for(int index=2;index<=20&&isTaken(name);++index)
                name=originalName.completeBaseName()+QStringLiteral(" (%1)").arg(index)+extension;
        }
        if(!safeName(name)||isTaken(name)){
            append(tr("A file with that name already exists in the destination folder."));
            return true;
        }
        if(resume){
            if(!prepareResumableDownload(directory,id,name,bytes))return false;
            const auto retryParent=row.value("retryParent").toString();
            const auto stage=QFile::encodeName(resumedDownloadStage_).toHex();
            if(mf::drive::id(retryParent.toStdString())){
                command="QUEUED-RESUME-LARGE "+retryParent.toLatin1()+' '+id.toLatin1()+' '+
                    QByteArray::number(bytes)+' '+original.toUtf8().toHex()+' '+stage;
            }else command="RESUME-SAVE-LARGE "+id.toLatin1()+' '+QByteArray::number(bytes)+' '+stage;
        }else{
            if(!prepareLargeDownload(directory,bytes))return false;
            command="SAVE-LARGE "+id.toLatin1()+' '+QByteArray::number(bytes)+' '+
                QFile::encodeName(savedDownloadStage_->path()).toHex();
        }
        std::string parsedId,parsedPath;
        std::uint64_t count=0;
        if(!command.startsWith("QUEUED-RESUME-LARGE ")&&
           !mf::download::savedRequest(command.toStdString(),parsedId,count,parsedPath)){
            savedDownloadStage_.reset();
            resumedDownloadStage_.clear();
            return false;
        }
    }else{
        command="DOWNLOAD "+id.toLatin1()+' '+QByteArray::number(bytes);
        std::string parsed;
        std::uint64_t count=0;
        if(!mf::download::request(command.toStdString(),parsed,count)||!prepareProgress(bytes))return false;
    }
    downloadName_=name;
    downloadFolder_=folder;
    transferName_=name;
    transferSource_.clear();
    downloadBytes_=bytes;
    openAfterDownload_=openAfter;
    activeSavedDownload_.clear();
    const auto parent=row.contains("retryParent")?row.value("retryParent").toString():
        (viewMode_.isEmpty()?id_:QString());
    if(resume&&mf::drive::id(parent.toStdString())){
        activeSavedDownload_={{"account",accountIdentity_},{"id",id},{"retryParent",parent},
            {"cloudName",original},{"name",name},{"folder",folder},{"bytes",QString::number(bytes)}};
        if(deferredDownload().isEmpty()){
            savedDownloadRetry_=activeSavedDownload_;
            if(offline_.accepts(accountIdentity_))
                offline_.setDeferredDownload(accountIdentity_,QJsonObject::fromVariantMap(savedDownloadRetry_));
        }
    }
    command+='\n';
    send(command,DownloadReply,large?3630000:630000);
    if(downloading()&&!syncing())notify(tr("Downloading selected file. Keep Newuser Storage M open."),tr("Downloading…"));
    return downloading();
}

bool LiveAccount::deferSavedDownload()
{
    const auto pending=deferredDownload();
    if (activeSavedDownload_.isEmpty()||accountIdentity_.isEmpty()||
        (!pending.isEmpty()&&pending!=activeSavedDownload_)||
        resumedDownloadStage_.isEmpty()||transferNetworkReady()) return false;
    savedDownloadRetry_=activeSavedDownload_;
    if (offline_.accepts(accountIdentity_))
        offline_.setDeferredDownload(accountIdentity_,QJsonObject::fromVariantMap(savedDownloadRetry_));
    silentRestoreAttempted_=false;
    return true;
}

QVariantMap LiveAccount::deferredDownload() const
{
    if (!savedDownloadRetry_.isEmpty()) return savedDownloadRetry_;
    if (offlineReady()&&offline_.accepts(accountIdentity_)) return offline_.deferredDownload().toVariantMap();
    return {};
}

bool LiveAccount::clearDeferredDownload()
{
    const auto account=deferredDownload().value("account").toString();
    if (!account.isEmpty()&&offline_.account()==account&&!offline_.setDeferredDownload(account,QJsonObject()))
        return false;
    savedDownloadRetry_.clear();
    return true;
}

bool LiveAccount::downloadWaitingForNetwork() const
{
    if (!foreground()||screenOff_||touchLocked_||!activeSavedDownload_.isEmpty()) return false;
    const auto job=deferredDownload();
    return !job.isEmpty()&&(accountIdentity_.isEmpty()||job.value("account").toString()==accountIdentity_);
}

void LiveAccount::cancelDeferredDownload()
{
    if (!downloadWaitingForNetwork()) return;
    append(clearDeferredDownload()?tr("Transfer cancelled."):tr("Could not save the protected transfer queue."));
}

void LiveAccount::retrySavedDownload()
{
    if (!downloadWaitingForNetwork()||!transferNetworkReady()) return;
    if (idle()&&remembered_.hasRecord()) {
        restoreSilently();
        return;
    }
    if (!active()||busy()||sharedUpload_||syncing()||!cache_||accountIdentity_.isEmpty()) return;
    auto job=deferredDownload();
    if(job.value("account").toString()!=accountIdentity_) return;
    const auto name=job.value("name").toString();
    const auto cloudName=job.value("cloudName").toString();
    if(!cloudName.isEmpty())job.insert("name",cloudName);
    else {
        // Old vaults stored the destination filename but no verified parent.
        // The worker can safely resume these only when the item is displayed.
        bool found=false;
        for(const auto& item:browserEntries_){
            const auto row=item.toMap();
            if(row.value("id")==job.value("id")&&row.value("bytes")==job.value("bytes")){
                job.insert("name",row.value("name"));
                found=true;
                break;
            }
        }
        if(!found)return;
    }
    if(!clearDeferredDownload()){
        append(tr("Could not save the protected transfer queue."));
        return;
    }
    if(!downloadItem(job,false,job.value("folder").toString(),name,true))
        append(tr("Could not resume the download. Check the file and destination before trying again."));
}
QString LiveAccount::downloadCheckpoint(const QString& directory,const QString& id,const QString& name,quint64 bytes) const
{
    if(accountIdentity_.isEmpty()||!approvedDeviceDirectory(directory)||!mf::drive::id(id.toStdString())||
       !safeName(name)||!bytes||bytes>mf::download::maxSavedBytes)return {};
    const auto key=accountIdentity_.toUtf8()+'\n'+id.toLatin1()+'\n'+name.toUtf8()+'\n'+QByteArray::number(bytes);
    const auto identity=QCryptographicHash::hash(key,QCryptographicHash::Sha256).toHex().left(32);
    return QDir(directory).filePath(QString::fromLatin1(mf::download::resumePrefix)+QString::fromLatin1(identity));
}

void LiveAccount::discardDownloadProgress(const QString& id,const QString& folder,const QString& name)
{
    if(!active()||busy()||!displayed(id))return;
    const auto directory=folder.isEmpty()?downloadDestination():folder;
    for(const auto& item:browserEntries_){
        const auto row=item.toMap();
        if(row.value("id").toString()!=id)continue;
        discardCheckpoint(downloadCheckpoint(directory,id,name,row.value("bytes").toULongLong()));
        return;
    }
}

void LiveAccount::discardCheckpoint(const QString& stage)
{
    if(stage.isEmpty())return;
    const auto path=QFile::encodeName(stage);
    const int fd=open(path.constData(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0&&errno==ENOENT){append(tr("There is no saved progress for this filename."));return;}
    bool cleared=false;
    if(mf::download::privateDirectory(fd)){
        const int partial=openat(fd,mf::download::payload,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
        const bool available=partial<0?errno==ENOENT:!flock(partial,LOCK_EX|LOCK_NB);
        if(available)cleared=(!unlinkat(fd,mf::download::payload,0)||errno==ENOENT)&&!rmdir(path.constData());
        if(partial>=0)close(partial);
    }
    if(fd>=0)close(fd);
    append(cleared?tr("Saved download progress removed."):tr("Could not remove saved download progress."));
}

QString LiveAccount::openDownloadCheckpoint(const QString& directory,const QString& id,const QString& name,quint64 bytes) const
{
    const auto stage=downloadCheckpoint(directory,id,name,bytes);
    if(stage.isEmpty())return {};
    const auto native=QFile::encodeName(stage);
    if(native.size()>int(mf::drive::maxName)||(mkdir(native.constData(),0700)&&errno!=EEXIST))return {};
    const int fd=open(native.constData(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    const bool valid=mf::download::privateDirectory(fd);
    if(fd>=0)close(fd);
    return valid?stage:QString();
}

bool LiveAccount::prepareResumableDownload(const QString& directory,const QString& id,const QString& name,quint64 bytes)
{
    const auto stage=openDownloadCheckpoint(directory,id,name,bytes);
    if(stage.isEmpty()||!prepareProgress(bytes))return false;
    resumedDownloadStage_=stage;
    return true;
}

bool LiveAccount::prepareLargeDownload(const QString& directory,quint64 bytes)
{
    if(!approvedDeviceDirectory(directory)||bytes<=mf::download::maxBytes||bytes>mf::download::maxSavedBytes)return false;
    std::unique_ptr<QTemporaryDir> stage(new QTemporaryDir(QDir(directory).filePath(
        QString::fromLatin1(mf::download::savedPrefix)+QStringLiteral("XXXXXX"))));
    if(!stage->isValid()||QFile::encodeName(stage->path()).size()>int(mf::drive::maxName)||!prepareProgress(bytes))return false;
    savedDownloadStage_=std::move(stage);
    return true;
}

QByteArray LiveAccount::prepareLargeUpload(const QString& source,const QString& folder,const QString& name,
                                           quint64 bytes,const QString& stamp,const QString& replacing,bool resume)
{
    const QFileInfo file(source);
    if(!cache_||file.canonicalFilePath()!=file.absoluteFilePath()||
       (!approvedDeviceDirectory(file.absolutePath())&&!readableRemovableFile(source))||
       (resume?!bytes:bytes<=mf::download::maxBytes)||bytes>mf::download::maxSavedBytes)return {};
    const auto downloads=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if(!approvedDeviceDirectory(downloads))return {};
    std::unique_ptr<QTemporaryDir> stage(new QTemporaryDir(QDir(downloads).filePath(
        QString::fromLatin1(mf::upload::stagePrefix)+QStringLiteral("XXXXXX"))));
    if(!stage->isValid())return {};
    QByteArray frame=replacing.isEmpty()?
        (resume?"RESUME-UPLOAD ":stamp.isEmpty()?"UPLOAD-LARGE ":"QUEUED-PUT-LARGE "):
        (resume?"SYNC-RESUME-PUT ":"SYNC-PUT-LARGE ");
    frame+=folder.toLatin1()+' ';
    if(!replacing.isEmpty())frame+=replacing.toLatin1()+' ';
    frame+=name.toUtf8().toHex()+' '+QByteArray::number(bytes)+' '+
        QFile::encodeName(source).toHex()+' '+QFile::encodeName(stage->path()).toHex();
    if(!stamp.isEmpty())frame+=' '+stamp.toLatin1();
    std::string parent,filename,path,staging,sourceStamp;
    std::uint64_t parsed=0;
    mf::mirror::Request request;
    const bool valid=replacing.isEmpty()?
        mf::upload::largeRequest(frame.toStdString(),parent,filename,parsed,path,staging,sourceStamp):
        mf::mirror::request(frame.toStdString(),request);
    if(!valid||
       !prepareProgress(bytes)||
       !mf::progress::marker(mf::progress::path(QFile::encodeName(cache_->path()).toStdString(),mf::progress::copying),true))
        return {};
    savedUploadStage_=std::move(stage);
    copyingUpload_=true;
    transferDetail_=tr("Preparing upload copy…");
    frame+='\n';
    return frame;
}

bool LiveAccount::clearUploadSnapshot()
{
    if(savedUploadStage_){
        if(!savedUploadStage_->remove())return false;
        savedUploadStage_.reset();
        return true;
    }
    return cache_&&QFile::remove(QDir(cache_->path()).filePath(QString::fromLatin1(mf::upload::payload)));
}

void LiveAccount::refreshLocalFiles(){
    localFiles_.clear();if(!canMutate()){emit changed();return;}
    const auto dir=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if(!dir.isEmpty()){
        QDirIterator it(dir,QDir::Files|QDir::Readable|QDir::NoSymLinks,QDirIterator::NoIteratorFlags);
        for(unsigned seen=0;seen<200&&localFiles_.size()<40&&it.hasNext();++seen){
            it.next();const auto info=it.fileInfo();
            if(info.isFile()&&!info.isSymLink()&&info.size()>=0&&quint64(info.size())<=mf::download::maxSavedBytes&&safeName(info.fileName()))localFiles_.append(info.fileName());
        }
        localFiles_.sort(Qt::CaseInsensitive);
    }
    emit changed();
}
void LiveAccount::upload(const QString& filename){
    if(!canMutate()||!cache_)return;
    if(!safeName(filename)){append(tr("Enter a valid file name in Downloads, without a path."));return;}
    uploadFrom(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),filename,filename);
}

void LiveAccount::uploadFrom(const QString& directory,const QString& filename,const QString& uploadName){
    if ((!canMutate()&&!canWriteShared()) || !cache_ || !safeName(uploadName)) return;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){
        append(tr("Connect to Wi-Fi to upload this file."));
        return;
    }
    const auto folder=canWriteShared()?viewTerm_:id_;
    const auto source=QDir(directory).filePath(filename);
    const auto size=QFileInfo(source).size();
    const bool resumable=size>0&&prefs_.resumeQueuedUploads()&&offlineReady()&&readableDeviceFile(source)==source;
    if(resumable||size>qint64(mf::download::maxBytes)){
        const auto stamp=resumable?largeUploadStamp(source,quint64(size)):QString();
        auto command=resumable&&stamp.isEmpty()?QByteArray():
            prepareLargeUpload(source,folder,uploadName,quint64(size),stamp,{},resumable);
        if(!command.isEmpty()&&resumable){
            const QJsonObject job{{"kind","upload"},{"folder",folder},{"name",uploadName},{"path",source},
                                  {"bytes",QString::number(size)},{"stamp",stamp}};
            if(!loadUploadProgress(job))command.clear();
        }
        if(command.isEmpty()){
            savedUploadStage_.reset();
            clearProgress();
            append(tr("Could not prepare the large upload. Check the source and free space in Downloads."));
            return;
        }
        transferName_=uploadName;
        transferSource_=source;
        localFiles_.clear();
        emit clearInput();
        status_=tr("Preparing large upload…");
        send(command,UploadReply,3630000);
        return;
    }
    std::uint64_t bytes=0;
    if(directory.isEmpty()||!mf::upload::stage(QFile::encodeName(directory).toStdString(),QFile::encodeName(filename).toStdString(),QFile::encodeName(cache_->path()).toStdString(),bytes)){
        append(tr("Could not stage the selected file. Check its name, size, permissions, and available RAM."));return;
    }
    if(!prepareProgress(quint64(bytes))){
        if(!QFile::remove(cache_->path()+QLatin1Char('/')+QString::fromLatin1(mf::upload::payload))){stop(tr("Could not clear private upload staging."));return;}
        append(tr("Cannot prepare transfer progress storage."));return;
    }
    QByteArray command="UPLOAD "+folder.toLatin1()+" "+uploadName.toUtf8().toHex()+" "+QByteArray::number(qulonglong(bytes))+"\n";
    transferName_=filename;transferSource_=QDir(directory).filePath(filename);
    localFiles_.clear();emit clearInput();send(command,UploadReply,630000);
    if(expected_==UploadReply)notify(tr("Uploading selected file to the displayed folder. Keep Newuser Storage M open."),tr("Uploading…"));
}
void LiveAccount::makeFolder(const QString& name){
    if(!canMutate()&&!canWriteShared())return;
    if(!safeName(name)){append(tr("Enter a valid new folder name."));return;}
    const auto folder=canWriteShared()?viewTerm_:id_;
    QByteArray command="MKDIR "+folder.toLatin1()+" "+name.toUtf8().toHex()+"\n";
    localFiles_.clear();emit clearInput();send(command,FolderReply,35000);
    if(expected_==FolderReply)append(tr("Creating folder. Keep Newuser Storage M open."));
}
void LiveAccount::manage(QByteArray command,const QString& action){
    if(!canMutate()&&!(action!="COPY"&&canRenameShared()))return;
    mf::manage::Command parsed;
    if(!mf::manage::request(command.toStdString(),parsed))return;
    bool selected=false,target=false;
    for(const auto& value:browserEntries_){const auto row=value.toMap();const auto id=row.value(QStringLiteral("id")).toString().toStdString();
        if(id==parsed.source)selected=true;
        if(id==parsed.argument&&row.value(QStringLiteral("directory")).toBool())target=true;
    }
    if(!selected||((parsed.action==mf::manage::Action::Move||parsed.action==mf::manage::Action::Copy)&&!target&&parsed.argument!=parent_.toStdString()))return;
    managementAction_=action;command+='\n';localFiles_.clear();emit clearInput();send(command,ManageReply,35000);
    if(expected_==ManageReply)append(tr("Updating cloud item. Keep Newuser Storage M open."));
}
void LiveAccount::renameNode(const QString& id,const QString& name){
    if(!safeName(name)){append(tr("Enter a valid new name."));return;}
    manage("RENAME "+id.toLatin1()+" "+name.toUtf8().toHex(),QStringLiteral("RENAME"));
}
void LiveAccount::moveNode(const QString& id,const QString& target){manage("MOVE "+id.toLatin1()+" "+target.toLatin1(),QStringLiteral("MOVE"));}
void LiveAccount::trashNode(const QString& id)
{
    if (canRenameShared()) manage("TRASH "+id.toLatin1(),QStringLiteral("TRASH"));
    else trashMany(QStringList{id});
}
void LiveAccount::logout(){if(active()&&!busy()&&!storageBusy()){QByteArray command("REVOKE\n");send(command,LogoutReply,35000);}}
void LiveAccount::toggleFilePause()
{
    if(!canPauseFileTransfer()||!cache_)return;
    const auto marker=mf::progress::path(QFile::encodeName(cache_->path()).toStdString(),mf::progress::pauseRequest);
    if(!mf::progress::marker(marker,!filePauseRequested_)){
        append(tr("Could not change the transfer pause state."));
        return;
    }
    filePauseRequested_=!filePauseRequested_;
    pollProgress(true);
}
void LiveAccount::cancelTransfer()
{
    if (!canCancelTransfer() || !cache_) return;
    const auto marker = QFile::encodeName(QDir(cache_->path()).filePath(
        QString::fromLatin1(mf::progress::cancellation)));
    const int fd = open(marker.constData(), O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC, 0600);
    if (fd < 0) { append(tr("Could not request cancellation.")); return; }
    close(fd);
    cancelRequested_ = true;
    if (!activeSavedDownload_.isEmpty()&&deferredDownload()==activeSavedDownload_)
        clearDeferredDownload();
    if (queuedTransfer_) queuePause_ = true;
    if(folderSync_&&folderSync_->oneShot)syncPauseRequested_=true;
    append(tr("Cancelling transfer…"));
}
void LiveAccount::cancel()
{
    setQueueReconnect(false);
    clearDeferredDownload();
    savedDownloadRetry_.clear();
    activeSavedDownload_.clear();
    queueReconnectAccount_.clear();
    if(folderSync_&&folderSync_->oneShot){
        syncPauseRequested_=true;
        endFolderSync(QString(),false);
    }
    keepUploadProgress();
    remembered_.invalidate();
    offlineMoveTimer_.stop();
    offline_.lock();
    storageStatus_.clear();
    emit clearInput();
    if(process_)stop(tr("Session ended."));
}
void LiveAccount::stop(const QString& reason,bool revoked,bool retained){
    clearRememberedTree();
    accountDetailsTimer_.stop();
    accountDetailsPending_ = initialFolderOpened_ = false;
    nodeCacheTimer_.stop();
    offline_.cancelNodeCache();
    nodeCacheRestoring_ = false;
    finishReconnect(false);
    savedTreeLoading_ = false;
    const auto watched = reconnectWatcher_.directories();
    if (!watched.isEmpty()) reconnectWatcher_.removePaths(watched);
    reconnectRefreshPending_ = false;
    wipe(nodeCacheContext_);
    nodeCacheAccount_.clear();
    nodeCacheRestored_ = false;
    rememberAfterLogin_ = false;
    previewEditUpload_ = 0;
    if(!revoked)keepUploadProgress();
    uploadProgressId_.clear();
    const bool mutationUncertain=mutating();
    if (revoked) clearDeferredDownload();
    else if (expected_==DownloadReply&&!cancelRequested_) deferSavedDownload();
    activeSavedDownload_.clear();
    const bool activeQueuedRead=(queuedTransfer_&&expected_==DownloadReply) ||
        (expected_==TransferBatchReply&&!queueBatchUpload_);
    const bool queuedUploadNeedsCheck=(queuedTransfer_&&(expected_==UploadReply||
        expected_==QueuedUploadReply||expected_==QueueUploadCheckReply))||
        (expected_==TransferBatchReply&&queueBatchUpload_);
    if(!revoked&&(activeQueuedRead||queuedUploadNeedsCheck)&&!cancelRequested_&&!queuePause_&&
       !accountIdentity_.isEmpty()){
        const bool waiting=!transferNetworkReady()||!queueReconnectAttempted_;
        setQueueReconnect(waiting);
        if(waiting)silentRestoreAttempted_=false;
    }else if(revoked||queuePause_||cancelRequested_){
        setQueueReconnect(false);
        queueReconnectAccount_.clear();
    }
    if (restoringSaved_) {
        restoringSaved_ = false;
        storageStatus_ = reason;
    }
    if(offlineJob_)endOffline(QString(),false,false);
    if(folderSync_){
        folderSync_->interrupted=!revoked&&(!folderCopyReconnectAttempted_||!transferNetworkReady());
        endFolderSync(QString(),false);
    }
    syncViewNeedsRestore_ = false;
    syncPauseRequested_ = false;
    scheduledSyncRunning_ = false;
    remoteSyncTimer_.stop();
    clearSyncWatches();
    syncConflicts_.clear();
    resolvableConflicts_.clear();
    pendingResolution_.clear();
    usingSavedSession_ = false;
    if(revoked)offline_.lock();
    switchingAccount_=revokingForSwitch_=false;
    nextAccount_.clear();
    fileRequestAction_.clear();fileRequestFolder_.clear();fileRequestPage_.clear();
    fileRequestTitle_.clear();fileRequestFolderName_.clear();
    transientFileRequests_={};
    requestCatalog_.clear();requestCatalogTitles_.clear();
    requestCatalogAction_.clear();requestCatalogPage_.clear();requestCatalogUpload_.clear();
    accountIdentity_.clear();
    rootFolderId_.clear();
    accountSessions_.clear();
    queueRunning_ = queuedTransfer_ = queuePause_ = cancelRequested_ = false;
    fileVersions_.clear();
    versionFile_.clear();
    cloudAction_.clear();
    publicPreview_.clear();publicDestination_.clear();requestedPublicFolder_.clear();
    accountActivity_.clear();activityKind_.clear();activityOffset_=0;
    alertBaseline_=false;latestAlertTime_=0;latestAlertIds_.clear();
    contactSecurity_.clear();contactSecurityId_.clear();deviceBackups_.clear();deviceBackupPage_=0;deviceBackupsMore_=false;
    accountTwoFactor_=-1;accountTwoFactorSeed_.clear();
    accessAction_.clear();
    pickSingle_.clear();nextPickSingle_.clear();
    sharedMoveId_.clear();sharedMoveFolder_.clear();
    megaPlans_.clear();
    albums_.clear();albumOffset_=albumTotal_=0;incomingAccess_.clear();
    folderAccessId_.clear();folderAccess_.clear();folderAccessReady_=false;
    if (!sharedPaths_.isEmpty()) sharedUploadMessage_ = reason;
    deviceUploadPaths_.clear();
    deviceUploadDestination_.clear();
    sharedUpload_ = false;
    sharedDestination_.clear();
    queuedUploadFolder_.clear();
    queuedUploadLabel_.clear();
    sharedPaths_.clear();
    sharedTextRam_.reset();
    shareAfterDownload_ = false;
    previewAfterDownload_ = false;
    openWithAfterDownload_ = false;
    clearPreviews();
    deadline_.stop();clearProgress();wipe(pendingLogin_);openAfterDownload_=false;auto* p=process_;process_=nullptr;const bool uncertain=submitted_&&!revoked&&!retained;phase_=Idle;expected_=None;started_=submitted_=false;
    wipe(output_);entries_.clear();localFiles_.clear();accountInfo_.clear();transferHistory_.clear();transferName_.clear();title_.clear();id_.clear();parent_.clear();requested_.clear();downloadName_.clear();managementAction_.clear();pickLabel_.clear();pickIds_.clear();pickFolder_.clear();nextPickLabel_.clear();nextPickIds_.clear();nextPickFolder_.clear();viewMode_.clear();viewTerm_.clear();requestedView_.clear();requestedTerm_.clear();sort_=QStringLiteral("NAME");downloadBytes_=0;offset_=total_=requestedOffset_=0;
    transferSource_.clear();
    managementBatchItems_.clear();
    downloadFolder_.clear();
    browserEntries_.clear();browserRows_.clear();browserSelection_.clear();browserPages_=browserStart_=0;requestedScroll_=false;
    nodeInfo_.clear();nodeInfoId_.clear();nodeInfoUpdateRefused_=false;
    linkItem_.clear();
    albumLinkChange_=false;
    if(p){p->disconnect(this);if(p->state()!=QProcess::NotRunning){p->kill();p->waitForFinished(1500);}p->deleteLater();}
    // Do not remove a directory while a process may still be using it.
    if(p&&p->state()!=QProcess::NotRunning){
        if(cache_)cache_->setAutoRemove(false);
        if(savedDownloadStage_)savedDownloadStage_->setAutoRemove(false);
        if(savedUploadStage_)savedUploadStage_->setAutoRemove(false);
        for(const auto& stage:queueBatchStages_)if(stage)stage->setAutoRemove(false);
    }
    savedDownloadStage_.reset();
    savedUploadStage_.reset();
    queueBatchStages_.clear();
    queueBatchPaths_.clear();
    queueBatchUploadIds_.clear();
    queueAdmissionStamps_.clear();
    queueBatchUpload_=false;
    resumedDownloadStage_.clear();
    cache_.reset();emit clearInput();
    const auto message=mutationUncertain?reason+tr(" A cloud change may have completed; inspect the destination in the official MEGA client before retrying."):reason;
    append(uncertain?message+tr(" Remote session may remain; revoke it in the official MEGA client."):message);
    if(backgroundSyncMode()&&!unattendedEnding_)finishUnattended(false);
}
bool LiveAccount::prepareProgress(quint64 bytes)
{
    if (!cache_) return false;
    const auto directory = QFile::encodeName(cache_->path()).toStdString();
    if (!mf::progress::marker(mf::progress::path(directory, mf::progress::cancellation), false) ||
        !mf::progress::reset(directory)) return false;

    cancelRequested_ = filePauseRequested_ = copyingUpload_ = false;
    transferTotal_ = bytes;
    transferBytes_ = 0;
    transferPercent_ = -1;
    transferDetail_ = tr("Preparing transfer…");
    emit progressChanged();
    return true;
}

void LiveAccount::pollProgress(bool pauseChanged)
{
    const auto previousPercent = transferPercent_;
    const auto previousDetail = transferDetail_;
    if (transferring() && cache_) {
        keepUploadProgress();
        readProgressDisplay();
    }
    // The worker can report the same sample across several timer ticks.
    if (pauseChanged || transferPercent_ != previousPercent || transferDetail_ != previousDetail)
        emit progressChanged();
}

void LiveAccount::readProgressDisplay()
{
    const auto directory = QFile::encodeName(cache_->path()).toStdString();
    const auto hasMarker = [&directory](const char* name){
        return access(mf::progress::path(directory, name).c_str(), F_OK) == 0;
    };
    if (hasMarker(mf::progress::verifying)) {
        transferDetail_ = cancelRequested_ ? tr("Stopping after verification…") : tr("Verifying downloaded file…");
        return;
    }
    const bool paused = hasMarker(mf::progress::pauseConfirmed);
    if (!cancelRequested_ && (filePauseRequested_ || paused)) {
        transferDetail_ = !paused ? tr("Pausing…") : filePauseRequested_ ? tr("Paused") : tr("Resuming…");
        return;
    }

    const bool copying = hasMarker(mf::progress::copying);
    if (copying != copyingUpload_) {
        copyingUpload_ = copying;
        transferBytes_ = 0;
        transferPercent_ = -1;
        transferDetail_ = tr("Preparing transfer…");
    }
    mf::progress::Sample sample;
    if (!mf::progress::read(directory, sample) || sample.total != transferTotal_ || sample.bytes < transferBytes_)
        return;

    transferBytes_ = sample.bytes;
    transferPercent_ = sample.total ? int(100 * sample.bytes / sample.total) : 0;
    constexpr double MiB = 1024.0 * 1024.0;
    transferDetail_ = copying
        ? tr("Copying %1 / %2 MiB").arg(sample.bytes / MiB, 0, 'f', 1).arg(sample.total / MiB, 0, 'f', 1)
        : tr("%1 / %2 MiB · %3 KiB/s").arg(sample.bytes / MiB, 0, 'f', 1)
              .arg(sample.total / MiB, 0, 'f', 1).arg(sample.speed / 1024.0, 0, 'f', 0);
}

void LiveAccount::clearProgress()
{
    progressTimer_.stop();
    filePauseRequested_ = copyingUpload_ = false;
    transferTotal_ = transferBytes_ = 0;
    transferPercent_ = -1;
    transferDetail_.clear();
    emit progressChanged();
}

#include "reconnect.inc"
#include "livebrowser.inc"
#include "lifecycle.inc"
#include "accountgui.inc"
#include "accountaccess.inc"

#include "offlinesync.inc"

#include "sharing.inc"
#include "foldersync.inc"

#include "cloudactions.inc"

#include "transferqueue.inc"

#include "mediapreview.inc"

#include "unattendedsync.inc"

#include "filerequestgui.inc"
#include "apppasscode.inc"
