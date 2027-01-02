// Included by liveaccount.cpp. Settings and checkpoints share the encrypted vault.
namespace {
constexpr int syncEntryLimit = 768;
constexpr int syncFolderLimit = 128;
constexpr int syncMaxDepth = 24;
constexpr int defaultSyncMinutes = 15;
constexpr int syncJournalRunLimit = 4 * 1024 * 1024;
constexpr int syncJournalStoredLimit = 384 * 1024;

int syncMinutes(const QJsonObject& rule)
{
    return qBound(5, rule.value("minutes").toInt(defaultSyncMinutes), 1440);
}

bool excluded(const QString& name, const QStringList& patterns)
{
    for (const auto& pattern : patterns)
        if (QRegExp(pattern, Qt::CaseSensitive, QRegExp::WildcardUnix).exactMatch(name)) return true;
    return false;
}

QString mirrorDirectory(const QString& id,bool driveMirror)
{
    if (!mf::drive::id(id.toStdString())) return {};
    const auto documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documents.isEmpty()) return {};
    const auto name = driveMirror ? QStringLiteral("Drive-") + id : id;
    const QDir root(documents);
    return root.filePath(QStringLiteral("Newuser Storage M/") + name);
}

bool exactDirectory(const QString& path, bool create)
{
    if (path.isEmpty()) return false;
    if (create && !QDir().mkpath(path)) return false;
    const QFileInfo file(path);
    return file.isDir() && file.canonicalFilePath() == path;
}
QString folderIdentity(const QString& path)
{
    struct stat identity{};
    const auto native=QFile::encodeName(path);
    if(!approvedDeviceDirectory(path)||lstat(native.constData(),&identity)||
       !S_ISDIR(identity.st_mode)||identity.st_uid!=geteuid())return {};
    return QString::number(qulonglong(identity.st_dev))+QLatin1Char(':')+QString::number(qulonglong(identity.st_ino));
}
QString syncRoot(const QJsonObject& rule)
{
    const auto custom=rule.value("local").toString();
    return custom.isEmpty()?mirrorDirectory(rule.value("cloud").toString(),rule.value("driveMirror").toBool()):
        (approvedDeviceDirectory(custom)?custom:QString());
}

bool overlaps(const QString& a,const QString& b)
{
    return !a.isEmpty()&&!b.isEmpty()&&(a==b||a.startsWith(b+QLatin1Char('/'))||b.startsWith(a+QLatin1Char('/')));
}

QByteArray fileHash(const QString& path,QString* stamp)
{
    const auto native = QFile::encodeName(path);
    const int fd = open(native.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return {};
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        close(fd);
        return {};
    }
    struct stat before{}, after{};
    if (!mf::upload::sourceFile(fd,before,mf::download::maxSavedBytes)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file) || !mf::upload::sourceFile(fd,after,mf::download::maxSavedBytes) ||
        !mf::upload::sameSource(before, after)) return {};
    if(stamp)*stamp=QString::fromStdString(mf::upload::sourceStamp(after));
    return hash.result().toHex();
}

bool replaceLocalFile(const QString& source, const QString& target, const QByteArray& expected)
{
    QFile input(source);
    QSaveFile output(target);
    output.setDirectWriteFallback(false);
    if (!input.open(QIODevice::ReadOnly) || !output.open(QIODevice::WriteOnly) ||
        !output.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) return false;
    while (!input.atEnd()) {
        const auto data = input.read(64 * 1024);
        if (data.isEmpty() || output.write(data) != data.size()) return false;
    }
    return fileHash(target) == expected && output.commit();
}

bool cameraMedia(const QFileInfo& file,int include)
{
    const auto ext = file.suffix().toLower();
    const bool photo=ext=="jpg"||ext=="jpeg"||ext=="png"||ext=="heic"||ext=="heif"||ext=="hif"||ext=="dng";
    const bool video=ext=="mp4"||ext=="mov"||ext=="mkv"||ext=="3gp"||ext=="hevc"||ext=="h265";
    return (photo&&include!=2)||(video&&include!=1);
}

QStringList cameraDirectories(const QString& custom=QString())
{
    if(!custom.isEmpty())return approvedDeviceDirectory(custom)?QStringList{custom}:QStringList();
    QStringList result;
    for (auto location : {QStandardPaths::PicturesLocation,QStandardPaths::MoviesLocation}) {
        const auto root = QStandardPaths::writableLocation(location);
        if (!root.isEmpty()) result << QDir(root).filePath(QStringLiteral("Camera"));
    }
    result.removeDuplicates();
    return result;
}

QString ruleKey(const QString& cloud, bool camera)
{
    return camera ? QStringLiteral("camera-") + cloud : cloud;
}
bool reusedCameraSource(const QJsonObject& rules,const QString& ignore,const QString& custom)
{
    const auto paths=cameraDirectories(custom);
    for(auto rule=rules.begin();rule!=rules.end();++rule){
        const auto other=rule.value().toObject();
        if(rule.key()==ignore||!other.value("camera").toBool())continue;
        const auto overlap=cameraDirectories(other.value("cameraSource").toString());
        for(const auto& path:paths)for(const auto& existing:overlap)
            if(overlaps(path,existing))return true;
    }
    return false;
}

void logSyncPath(FolderSync& job,const QString& path,const QString& result)
{
    if(job.oneShot||path.isEmpty())return;
    job.activityCounts.insert(result,job.activityCounts.value(result).toInt()+1);
    const QJsonObject row{{"path",path},{"result",result}};
    const int bytes=QJsonDocument(row).toJson(QJsonDocument::Compact).size()+1;
    if(job.activityBytes+bytes>syncJournalRunLimit){
        ++job.activityOmitted;
        return;
    }
    job.activityBytes+=bytes;
    job.activity.append(row);
}

void logSyncItem(FolderSync& job,const QString& result)
{
    logSyncPath(job,job.relative,result);
}

void rememberRevision(FolderSync& job, const QByteArray& local, const QString& cloud)
{
    job.baseline.insert(job.relative,
        QJsonObject{{"local", QString::fromLatin1(local)}, {"cloud", cloud}});
}

void addConflict(FolderSync& job, QStringList& messages)
{
    ++job.conflicts;
    logSyncItem(job,QStringLiteral("review"));
    if (messages.size() < 32) messages.append(job.relative);
}
}

QVariantList LiveAccount::syncPairs() const
{
    if (!offlineReady()) return {};
    QVariantList rows;
    const auto rules = offline_.syncRules();
    for (auto rule = rules.begin(); rule != rules.end(); ++rule) {
        const auto object = rule.value().toObject();
        const bool camera = object.value("camera").toBool();
        rows.append(QVariantMap{{"id", rule.key()}, {"name", object.value("name").toString()},
            {"cloud", object.value("cloud").toString()},
            {"camera", camera}, {"uploadOnly", object.value("uploadOnly").toBool()},
            {"downloadOnly",object.value("downloadOnly").toBool()},
            {"cameraSource",object.value("cameraSource").toString()}, {"cameraContents",object.value("cameraContents").toInt()},
            {"chargingOnly",camera&&object.value("chargingOnly").toBool()},
            {"minutes", syncMinutes(object)}, {"wifiOnly", object.value("wifiOnly").toBool()},
            {"exclusions", object.value("exclusions").toString()},
            {"paused", object.value("paused").toBool()},
            {"local", camera ? cameraDirectories(object.value("cameraSource").toString()).join(QStringLiteral(", ")) :
             syncRoot(object)},
            {"updated", QDateTime::fromMSecsSinceEpoch(object.value("updated").toString().toLongLong())},
            {"conflicts", object.value("conflicts").toInt()}});
    }
    return rows;
}

bool LiveAccount::savePairRule(const QString& id, const QJsonObject& rule)
{
    auto rules = offline_.syncRules();
    if (rule.isEmpty()) rules.remove(id);
    else rules.insert(id,rule);
    if (!offline_.setSyncRules(accountIdentity_,rules)) return false;
#ifdef STORAGEM_STORE
    const auto profile = unattendedProfile();
    if (!backgroundSyncMode() && !profile.isEmpty()) {
        const int seconds = closedSyncInterval();
        if (!seconds) closedSync::disable();
        else if (seconds != closedSync::interval() && !closedSync::schedule(profile, seconds))
            append(tr("Could not update unattended sync for this account."));
    }
#endif
    return true;
}

int LiveAccount::closedSyncInterval() const
{
    int shortest = 0;
    const auto rules = offline_.syncRules();
    for (auto it = rules.begin(); it != rules.end(); ++it) {
        const auto rule = it.value().toObject();
        if (rule.value("paused").toBool()) continue;
        const int seconds = syncMinutes(rule) * 60;
        if (!shortest || seconds < shortest) shortest = seconds;
    }
    return shortest;
}

QString LiveAccount::driveFilesRule() const
{
    const auto root=cloudDriveRoot();
    if(root.isEmpty()||!offlineReady())return {};
    const auto key=ruleKey(root,false);
    return offline_.syncRules().contains(key)?key:QString();
}

QString LiveAccount::driveFilesPath() const
{
    const auto key=driveFilesRule();
    return key.isEmpty()?QString():syncRoot(offline_.syncRules().value(key).toObject());
}

QString LiveAccount::driveMountPath() const
{
    const auto documents=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const auto root=cloudDriveRoot();
    if(root.isEmpty()||documents.isEmpty())return {};
    const auto path=QDir(documents).filePath(QStringLiteral("MEGA Drive-")+root);
    const QStorageInfo mounted(path);
    if(!mounted.isValid()||!mounted.isReady()||mounted.rootPath()!=path||
       !mounted.fileSystemType().startsWith("fuse")||!exactDirectory(path,false))return {};
    return path;
}

void LiveAccount::copyDrivePath(bool live)
{
    const auto path=live?driveMountPath():driveFilesPath();
    if(!path.isEmpty())if(auto* clipboard=QGuiApplication::clipboard())clipboard->setText(path);
}

void LiveAccount::copySyncPath(const QString& rule)
{
    if(!offlineReady()||!offline_.accepts(accountIdentity_))return;
    const auto config=offline_.syncRules().value(rule).toObject();
    if(config.isEmpty()||config.value("camera").toBool())return;
    const auto path=syncRoot(config);
    if(exactDirectory(path,false))if(auto* clipboard=QGuiApplication::clipboard())clipboard->setText(path);
}

bool LiveAccount::openDriveMount()
{
    const auto path=driveMountPath();
    if(path.isEmpty())return false;
    if(!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))append(path);
    return true;
}

void LiveAccount::addSyncPair(const QString& folder,int mode,const QString& localFolder,bool filesMirror)
{
    const bool rootMirror=folder==rootFolderId_&&mode==3;
    const bool driveMirror=mode==3&&(rootMirror||filesMirror);
    if (!canSync() || (!viewMode_.isEmpty()&&!rootMirror) || !mf::drive::id(folder.toStdString()) ||
        mode < 0 || mode > 3) return;
    const bool camera = mode == 1;
    const bool uploadOnly = mode == 2;
    const bool downloadOnly = mode == 3;
    QString name=folder==id_?title_:rootMirror?tr("Cloud Drive"):QString();
    for (const auto& entry : browserEntries_) {
        const auto row = entry.toMap();
        if (row.value("directory").toBool() && row.value("id").toString() == folder)
            name = row.value("name").toString();
    }
    if (!safeName(name)) return;
    const auto rules = offline_.syncRules();
    const auto key = ruleKey(folder,camera);
    if (rules.contains(key)) {
        append(tr("That folder already has a sync pair."));
        return;
    }
    const auto base=prefs_.syncFolder();
    const auto local=localFolder.isEmpty()&&!camera&&!base.isEmpty()?
        QDir(base).filePath(QFileInfo(mirrorDirectory(folder,driveMirror)).fileName()):localFolder;
    const bool create=localFolder.isEmpty()&&!camera;
    if ((!localFolder.isEmpty()&&!approvedDeviceDirectory(localFolder)) ||
        (create&&!base.isEmpty()&&!approvedDeviceDirectory(base))) {
        append(tr("The selected device folder is unavailable."));
        return;
    }
    if(camera&&reusedCameraSource(rules,QString(),localFolder)){
        append(tr("Choose a camera source that does not overlap another backup."));
        return;
    }
    QJsonObject rule{{"cloud",folder},{"name",name},{"camera",camera},{"uploadOnly",uploadOnly},
                     {"downloadOnly",downloadOnly}};
    if (!local.isEmpty()) rule.insert(camera?"cameraSource":"local",local);
    if(driveMirror)rule.insert("driveMirror",true);
    const auto chosen=camera?QString():local.isEmpty()?syncRoot(rule):local;
    for(auto other=rules.begin();!camera&&other!=rules.end();++other){
        const auto candidate=other.value().toObject();
        if(!candidate.value("camera").toBool()&&overlaps(chosen,syncRoot(candidate))){
            append(tr("That local folder overlaps an existing sync pair."));
            return;
        }
    }
    if ((!camera && (!exactDirectory(chosen,create) || !approvedDeviceDirectory(chosen))) || !savePairRule(key,rule)) {
        append(tr("Could not create the sync pair. Check folder access and the sync-pair limit."));
        return;
    }
    append(tr("Sync pair configured. Use Sync now to start."));
    if(driveMirror)runSyncPair(key);
}

void LiveAccount::configureSyncPair(const QString& rule, int minutes, bool wifiOnly,
                                    const QString& exclusions,int cameraContents,const QString& cameraSource,bool chargingOnly)
{
    if (!canSync() || minutes < 5 || minutes > 1440 || exclusions.size() > 512) return;
    auto config = offline_.syncRules().value(rule).toObject();
    if (config.isEmpty()) return;
    QStringList patterns;
    for (const auto& part : exclusions.split(QLatin1Char(','))) {
        const auto pattern = part.trimmed();
        if (pattern.isEmpty()) continue;
        if (pattern.contains(QLatin1Char('/')) || pattern.contains(QLatin1Char('\\')) ||
            pattern.size() > 64 || patterns.size() >= 16 ||
            !QRegExp(pattern, Qt::CaseSensitive, QRegExp::WildcardUnix).isValid()) {
            append(tr("Enter up to 16 filename patterns separated by commas."));
            return;
        }
        patterns.append(pattern);
    }
    config.insert("minutes", minutes);
    config.insert("wifiOnly", wifiOnly);
    config.insert("exclusions", patterns.join(QStringLiteral(", ")));
    if(config.value("camera").toBool()){
        if(cameraContents<0||cameraContents>2||(!cameraSource.isEmpty()&&!approvedDeviceDirectory(cameraSource)))return;
        if(reusedCameraSource(offline_.syncRules(),rule,cameraSource)){
            append(tr("Choose a camera source that does not overlap another backup."));
            return;
        }
        if(cameraSource!=config.value("cameraSource").toString())config.remove("baseline");
        config.insert("cameraContents",cameraContents);
        config.insert("cameraSource",cameraSource);
        config.insert("chargingOnly",chargingOnly);
    }
    append(savePairRule(rule,config) ? tr("Sync settings saved.") : tr("Could not save sync settings."));
}

void LiveAccount::retargetCameraBackup(const QString& rule,const QString& folder)
{
    if(!canSync()||!canMutate()||id_!=folder||!safeName(title_))return;
    auto rules=offline_.syncRules();
    auto config=rules.value(rule).toObject();
    const auto newRule=ruleKey(folder,true);
    if(!config.value("camera").toBool()||rule==newRule)return;
    if(rules.contains(newRule)){append(tr("This cloud folder already has a camera backup."));return;}
    config.insert("name",title_);
    config.insert("cloud",folder);
    config.remove("baseline");
    config.remove("updated");
    config.remove("conflicts");
    rules.remove(rule);
    rules.insert(newRule,config);
    if(offline_.setSyncRules(accountIdentity_,rules)){
        offlineAttempts_.remove(rule);
        append(tr("Camera backup destination updated."));
    }else append(tr("Could not save the camera backup destination."));
}

QVariantList LiveAccount::syncHistory(const QString& rule) const
{
    QVariantList summaries;
    if (!offlineReady()) return summaries;
    const auto history=offline_.syncRules().value(rule).toObject().value("history").toArray();
    for (const auto& value:history) {
        auto run=value.toObject();
        run.remove("items");
        run.remove("activity");
        summaries.append(run.toVariantMap());
    }
    return summaries;
}

QVariantList LiveAccount::syncRunItems(const QString& rule, int index, const QString& timestamp) const
{
    if (!offlineReady() || index < 0) return {};
    const auto run=offline_.syncRules().value(rule).toObject().value("history").toArray().at(index).toObject();
    if (run.value("when").toString()!=timestamp || timestamp.isEmpty()) return {};
    if (!run.contains("activity")) return run.value("items").toArray().toVariantList();
    const auto payload=QByteArray::fromBase64(run.value("activity").toString().toLatin1());
    if (payload.size()<4 || payload.size()>syncJournalStoredLimit ||
        qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(payload.constData()))>syncJournalRunLimit)
        return {};
    return QJsonDocument::fromJson(qUncompress(payload)).array().toVariantList();
}

bool LiveAccount::startFolderCopy(const QString& directory,bool upload)
{
    if(!active()||busy()||!cache_||screenOff_||touchLocked_||!approvedDeviceDirectory(directory))return false;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){
        append(tr("Connect to Wi-Fi to start copying this folder."));
        return false;
    }
    syncConflicts_.clear();
    resolvableConflicts_.clear();
    syncPauseRequested_=false;
    folderSync_.reset(new FolderSync);
    folderSync_->root=directory;
    folderSync_->oneShot=true;
    folderSync_->uploadOnly=upload;
    folderSync_->downloadOnly=!upload;
    return true;
}

QString LiveAccount::pendingFolderCopy()const
{
    if(!offlineReady()||!offline_.accepts(accountIdentity_))return {};
    return QFileInfo(offline_.folderCopy().value("local").toString()).fileName();
}

bool LiveAccount::pendingFolderUpload()const
{
    return !pendingFolderCopy().isEmpty()&&!offline_.folderCopy().value("pending").toObject().isEmpty();
}

void LiveAccount::forgetFolderCopy()
{
    if(!canSync())return;
    if(offline_.setFolderCopy(accountIdentity_,QJsonObject()))emit changed();
    else append(tr("Could not save the protected transfer queue."));
}

bool LiveAccount::saveFolderCopyRoot(const QString& cloud)
{
    auto& job=*folderSync_;
    if(!offline_.accepts(accountIdentity_))return true;
    const auto identity=folderIdentity(job.root);
    if(identity.isEmpty())return false;
    job.copyCheckpoint.insert("cloud",cloud);
    job.copyCheckpoint.insert("local",job.root);
    job.copyCheckpoint.insert("identity",identity);
    job.copyCheckpoint.insert("upload",job.uploadOnly);
    job.copyCheckpoint.insert("auto",true);
    return offline_.setFolderCopy(accountIdentity_,job.copyCheckpoint);
}

bool LiveAccount::guardFolderUpload(QByteArray& frame)
{
    const auto& job=*folderSync_;
    if(!job.oneShot||!offline_.accepts(accountIdentity_))return true;
    const auto pending=job.copyCheckpoint.value("pending").toObject();
    if(pending.contains(job.relative)&&!job.retryAmbiguousUploads){
        endFolderSync(tr("Queued upload could not be confirmed. Inspect its cloud destination before retrying."));
        return false;
    }
    guardedFolderUpload_=true;
    frame.prepend("GUARDED-UPLOAD ");
    return true;
}

bool LiveAccount::admitFolderUpload()
{
    auto& job=*folderSync_;
    auto pending=job.copyCheckpoint.value("pending").toObject();
    pending.insert(job.relative,true);
    job.copyCheckpoint.insert("pending",pending);
    job.copyCheckpoint.insert("baseline",job.baseline);
    return offline_.setFolderCopy(accountIdentity_,job.copyCheckpoint);
}

void LiveAccount::resumeFolderCopy(bool allowRetry)
{
    continueFolderCopy(false,allowRetry);
}

void LiveAccount::reconnectFolderCopy()
{
    if(folderCopyReconnectAttempted_||!transferNetworkReady())return;
    if(idle()&&foreground()&&offline_.folderCopy().value("auto").toBool()&&remembered_.hasRecord()){
        restoreSilently();
        return;
    }
    continueFolderCopy(true);
}

void LiveAccount::continueFolderCopy(bool automatic,bool allowRetry)
{
    if(!canSync())return;
    const auto copy=offline_.folderCopy();
    if(copy.isEmpty()||(automatic&&!copy.value("auto").toBool()))return;
    const auto local=copy.value("local").toString();
    const auto cloud=copy.value("cloud").toString();
    const auto identity=folderIdentity(local);
    if(identity.isEmpty()||identity!=copy.value("identity").toString()||
       !mf::drive::id(cloud.toStdString())||copy.value("baseline").toObject().size()>syncEntryLimit){
        if(!automatic)append(tr("The local sync folder or checkpoint is unavailable."));
        return;
    }
    if(!startFolderCopy(local,copy.value("upload").toBool()))return;
    folderCopyReconnectAttempted_=automatic;
    folderSync_->copyCheckpoint=copy;
    folderSync_->retryAmbiguousUploads=allowRetry;
    folderSync_->baseline=copy.value("baseline").toObject();
    folderSync_->pendingFolders.enqueue(FolderSync::Place{cloud,QString()});
    syncPairNextFolder();
}

void LiveAccount::copyFolderFromDevice(const QString& folder,const QString& deviceDirectory)
{
    const auto name=QFileInfo(deviceDirectory).fileName();
    if(!pendingFolderCopy().isEmpty()){
        append(tr("Resume or remove the interrupted folder copy in Transfers."));
        return;
    }
    if(!canMutate()||id_!=folder||!safeName(name)||!startFolderCopy(deviceDirectory,true))return;
    folderCopyReconnectAttempted_=false;
    folderSync_->copyCheckpoint.insert("parent",folder);
    folderSync_->copyCheckpoint.insert("name",name);
    folderSync_->action=FolderSync::CreateRoot;
    QByteArray frame="SYNC-FOLDER "+folder.toLatin1()+' '+name.toUtf8().toHex()+'\n';
    status_=tr("Creating the destination folder…");
    send(frame,SyncWriteReply,40000);
}

void LiveAccount::copyFolderToDevice(const QString& folder,const QString& deviceDirectory)
{
    if(!canMutate()||!mf::drive::id(folder.toStdString()))return;
    if(!pendingFolderCopy().isEmpty()){
        append(tr("Resume or remove the interrupted folder copy in Transfers."));
        return;
    }
    QString name;
    if(folder==id_)name=title_;
    else for(const auto& row:browserEntries_){
        const auto entry=row.toMap();
        if(entry.value("id").toString()==folder&&entry.value("directory").toBool()){
            name=entry.value("name").toString();
            break;
        }
    }
    const auto destination=deviceDirectory.isEmpty()?
        downloadDestination():deviceDirectory;
    if(!safeName(name)||!startFolderCopy(destination,false))return;
    const auto directory=QDir(destination);
    const auto target=directory.filePath(name);
    if(!directory.mkdir(name)||!approvedDeviceDirectory(target)){
        endFolderSync(tr("Could not create the local folder. Check for an existing folder with the same name."),false);
        return;
    }
    folderSync_->root=target;
    folderCopyReconnectAttempted_=false;
    if(!saveFolderCopyRoot(folder)){
        endFolderSync(tr("Could not save the protected transfer queue."),false);
        return;
    }
    folderSync_->pendingFolders.enqueue(FolderSync::Place{folder,QString()});
    status_=tr("Copying the cloud folder to this phone…");
    syncPairNextFolder();
}

void LiveAccount::setSyncPairPaused(const QString& rule, bool paused)
{
    if (!canSync()) return;
    auto object = offline_.syncRules().value(rule).toObject();
    if (object.isEmpty()) return;
    object.insert("paused",paused);
    if (savePairRule(rule,object)) append(paused ? tr("Sync paused.") : tr("Sync enabled."));
    else append(tr("Could not update the sync pair."));
}

void LiveAccount::removeSyncPair(const QString& rule)
{
    if (!canSync() || !offline_.syncRules().contains(rule)) return;
    if (savePairRule(rule,QJsonObject())) append(tr("Sync pair removed. Files were kept."));
    else append(tr("Could not remove the sync pair."));
}

void LiveAccount::openSyncDirectory(const QString& rule)
{
    if (!offlineReady()) return;
    const auto object = offline_.syncRules().value(rule).toObject();
    if (object.isEmpty() || object.value("camera").toBool()) return;
    const auto path = syncRoot(object);
    if (!exactDirectory(path,false) || !QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        append(tr("Open the Documents folder shown for this sync pair in File Browser."));
}

void LiveAccount::runSyncPair(const QString& rule)
{
    if (!canStartSync()) return;
    const auto config = offline_.syncRules().value(rule).toObject();
    const auto cloud = config.value("cloud").toString();
    const bool camera = config.value("camera").toBool();
    if (!mf::drive::id(cloud.toStdString()) || rule != ruleKey(cloud,camera)) return;
    if(camera&&config.value("chargingOnly").toBool()&&!chargerOn_){
        append(tr("Connect the charger to start this camera backup."));
        return;
    }
    const auto root = camera ? QString() : syncRoot(config);
    if ((!camera && !exactDirectory(root,false)) ||
        (camera && !config.value("cameraSource").toString().isEmpty() &&
         cameraDirectories(config.value("cameraSource").toString()).isEmpty()) ||
        config.value("baseline").toObject().size() > syncEntryLimit) {
        append(tr("The local sync folder or checkpoint is unavailable."));
        return;
    }
    syncConflicts_.clear();
    resolvableConflicts_.clear();
    syncPauseRequested_=false;
    folderSync_.reset(new FolderSync);
    folderSync_->ruleId = rule;
    folderSync_->rule = config;
    folderSync_->baseline = config.value("baseline").toObject();
    folderSync_->root = root;
    folderSync_->camera = camera;
    folderSync_->uploadOnly = !camera && config.value("uploadOnly").toBool();
    folderSync_->downloadOnly = !camera && config.value("downloadOnly").toBool();
    for (const auto& part : config.value("exclusions").toString().split(QLatin1Char(','))) {
        if (!part.trimmed().isEmpty()) folderSync_->exclusions.append(part.trimmed());
    }
    folderSync_->pendingFolders.enqueue(FolderSync::Place{cloud,QString()});
    offlineAttempts_.insert(rule,QDateTime::currentMSecsSinceEpoch());
    dueLocalChanges_.remove(rule);
    append(camera ? tr("Checking the camera roll…") : tr("Comparing the local and cloud folders…"));
    syncPairNextFolder();
}

void LiveAccount::syncPairNextFolder()
{
    if (!folderSync_) return;
    auto& job = *folderSync_;
    if (!syncAllowed() || (scheduledSyncRunning_ && folderSync_->rule.value("wifiOnly").toBool() && !wifiAvailable())) {
        endFolderSync(tr("Sync paused. Reopen Newuser Storage M to try again."),false);
        return;
    }
    if (job.pendingFolders.isEmpty()) {
        job.rule.insert("updated", QString::number(QDateTime::currentMSecsSinceEpoch()));
        job.rule.insert("conflicts", job.conflicts);
        job.completed=true;
        const auto notice = job.oneShot ?
            tr("Folder copy finished. %1 file(s) transferred, %2 item(s) need review.").arg(job.transferred).arg(job.conflicts) :
            job.conflicts ? tr("Sync finished. %1 item(s) need review.").arg(job.conflicts) :
            tr("Sync complete. %1 file(s) transferred.").arg(job.transferred);
        endFolderSync(notice);
        return;
    }

    job.current = job.pendingFolders.dequeue();
    if (job.seenFolders.contains(job.current.cloud) || job.seenFolders.size() >= syncFolderLimit ||
        job.current.relative.count(QLatin1Char('/')) >= syncMaxDepth) {
        endFolderSync(tr("Sync stopped at the folder or depth limit."));
        return;
    }
    job.seenFolders.insert(job.current.cloud);
    job.total = -1;
    job.cloud.clear();
    job.local.clear();
    job.action = FolderSync::None;
    syncPairBrowse(0);
}

void LiveAccount::syncPairBrowse(int offset)
{
    if (syncPauseRequested_) {
        endFolderSync(tr("Sync stopped. Completed changes were kept."));
        return;
    }
    if (!syncAllowed() || (scheduledSyncRunning_ && folderSync_->rule.value("wifiOnly").toBool() && !wifiAvailable())) {
        endFolderSync(tr("Sync paused."),false);
        return;
    }
    requestedOffset_ = offset;
    syncViewNeedsRestore_ = true;
    QByteArray frame = "BROWSE " + folderSync_->current.cloud.toLatin1() + " " +
        QByteArray::number(offset) + " NAME\n";
    send(frame,SyncPageReply,20000);
}

void LiveAccount::syncPairReadPage()
{
    auto& job = *folderSync_;
    mf::drive::Page page;
    if (!mf::drive::decode(output_.toStdString(),page) ||
        QString::fromStdString(page.id) != job.current.cloud || page.offset != std::size_t(requestedOffset_) ||
        (job.total >= 0 && page.total != std::size_t(job.total)) || page.total > syncEntryLimit ||
        (job.oneShot&&job.uploadOnly&&job.current.relative.isEmpty()&&
         (QString::fromStdString(page.parent)!=job.copyCheckpoint.value("parent").toString()||
          QString::fromStdString(page.name)!=job.copyCheckpoint.value("name").toString()))) {
        wipe(output_);
        endFolderSync(tr("A cloud folder changed, was unavailable, or exceeded the sync limit."));
        return;
    }
    wipe(output_);
    job.total = int(page.total);
    for (const auto& entry : page.entries) {
        const auto name = QString::fromStdString(entry.name);
        if (!safeName(name) || name.toUtf8().toStdString() != entry.name) continue;
        auto& item = job.cloud[name];
        if (!item.handle.isEmpty()) item.ambiguous = true;
        else {
            item.handle = QString::fromStdString(entry.id);
            item.bytes = entry.size;
            item.directory = entry.directory;
            item.modified = qint64(entry.modified)*1000;
        }
    }
    const auto next = page.offset + page.entries.size();
    if (next < page.total) {
        syncPairBrowse(int(next));
        return;
    }

    const auto local = job.current.relative.isEmpty() ? job.root : QDir(job.root).filePath(job.current.relative);
    QStringList sources;
    if (job.camera) sources = cameraDirectories(job.rule.value("cameraSource").toString());
    else if (exactDirectory(local,false)) sources << local;
    else {
        endFolderSync(tr("The local folder changed during sync."));
        return;
    }
    for (const auto& source : sources) {
        if (!exactDirectory(source,false)) continue;
        if(!job.oneShot&&job.localWatchPaths.size()<syncEntryLimit)job.localWatchPaths.insert(source);
        QDirIterator iter(source,QDir::Files|QDir::Dirs|QDir::NoDotAndDotDot);
        int scanned = 0;
        while (iter.hasNext()) {
            if (storeBuild() && backgroundSyncMode() && !unattendedMayRun()) {
                endFolderSync(tr("Sync stopped. Completed changes were kept."));
                return;
            }
            if (++scanned > syncEntryLimit) {
                endFolderSync(tr("The local folder exceeds the sync scan limit."));
                return;
            }
            iter.next();
            const auto file = iter.fileInfo();
            const auto relative=job.current.relative.isEmpty()?file.fileName():job.current.relative+'/'+file.fileName();
            if(file.isSymLink()||!safeName(file.fileName())){
                logSyncPath(job,displayName(relative.toUtf8().toStdString()),QStringLiteral("skip-unsupported"));
                continue;
            }
            if(job.camera&&(!file.isFile()||!cameraMedia(file,job.rule.value("cameraContents").toInt()))){
                logSyncPath(job,relative,QStringLiteral("skip-camera-type"));
                continue;
            }
            if(!job.oneShot&&job.localWatchPaths.size()<syncEntryLimit&&file.isFile()&&
               !excluded(file.fileName(),job.exclusions))job.localWatchPaths.insert(file.absoluteFilePath());
            auto& item = job.local[file.fileName()];
            if (!item.source.isEmpty()) item.ambiguous = true;
            else {
                item.source = file.absoluteFilePath();
                item.directory = file.isDir();
                item.bytes = file.size() < 0 ? 0 : quint64(file.size());
                item.modified = file.lastModified().toMSecsSinceEpoch();
            }
        }
    }
    QSet<QString> names;
    for (auto it=job.local.begin(); it!=job.local.end(); ++it) names.insert(it.key());
    if (!job.camera && !job.uploadOnly)
        for (auto it=job.cloud.begin(); it!=job.cloud.end(); ++it) names.insert(it.key());
    job.remaining = names.values();
    job.remaining.sort();
    syncPairNextItem();
}

void LiveAccount::resolveSyncConflict(const QString& path, int choice)
{
    if (!canSync() || choice < 0 || choice > 3) return;
    for (const auto& value : resolvableConflicts_) {
        const auto conflict = value.toMap();
        if (conflict.value("path").toString() != path) continue;
        if ((choice == 2) != conflict.value("deletion").toBool() ||
            (conflict.value("downloadOnly").toBool()&&(choice==0||choice==2))) return;
        pendingResolution_ = conflict;
        pendingResolution_.insert("choice", choice);
        runSyncPair(conflict.value("rule").toString());
        if (!folderSync_) pendingResolution_.clear();
        return;
    }
}

void LiveAccount::rememberConflictCandidate()
{
    const auto& job = *folderSync_;
    if (job.camera || job.uploadOnly || resolvableConflicts_.size() >= 32) return;
    const auto old = job.baseline.value(job.relative).toObject();
    const auto& cloud = job.cloudItem;
    const auto& local = job.localItem;
    const bool both = !cloud.handle.isEmpty() && !local.localHash.isEmpty();
    const bool deletedLocally = local.source.isEmpty() && !cloud.handle.isEmpty() &&
        cloud.handle == old.value("cloud").toString();
    const bool deletedInCloud = cloud.handle.isEmpty() && !local.localHash.isEmpty() &&
        local.localHash == old.value("local").toString().toLatin1();
    if (!both && !deletedLocally && !deletedInCloud) return;
    resolvableConflicts_.append(QVariantMap{{"path", job.relative}, {"rule", job.ruleId},
        {"cloud", cloud.handle}, {"cloudParent",job.current.cloud}, {"localHash", local.localHash},
        {"deletion", !both}, {"deletedLocally", deletedLocally}, {"downloadOnly",job.downloadOnly},
        {"cloudBytes",QString::number(cloud.bytes)},{"localBytes",QString::number(local.bytes)},
        {"cloudModified",QString::number(cloud.modified)},{"localModified",QString::number(local.modified)}});
}

void LiveAccount::syncPairNextItem()
{
    if (!folderSync_) return;
    auto& job = *folderSync_;
    if (syncPauseRequested_) {
        endFolderSync(tr("Sync stopped. Completed changes were kept."));
        return;
    }
    if (!syncAllowed() || (scheduledSyncRunning_ && folderSync_->rule.value("wifiOnly").toBool() && !wifiAvailable())) {
        endFolderSync(tr("Sync paused."),false);
        return;
    }
    while (!job.remaining.isEmpty()) {
        if (storeBuild() && backgroundSyncMode() && !unattendedMayRun()) {
            endFolderSync(tr("Sync stopped. Completed changes were kept."));
            return;
        }
        if(job.oneShot&&!transferNetworkReady()){
            endFolderSync(prefs_.wifiTransfers()?tr("The folder copy stopped when Wi-Fi disconnected. Completed files were kept."):
                tr("Sync paused. Reopen Newuser Storage M to try again."));
            return;
        }
        if (++job.processed > syncEntryLimit) {
            endFolderSync(tr("The selection exceeds the %1-item sync limit.").arg(syncEntryLimit));
            return;
        }
        job.name = job.remaining.takeFirst();
        job.relative = job.current.relative.isEmpty() ? job.name :
            job.current.relative + QLatin1Char('/') + job.name;
        if (excluded(job.name, job.exclusions)) {
            logSyncItem(job,QStringLiteral("skip-excluded"));
            continue;
        }
        job.localItem = job.local.value(job.name);
        job.cloudItem = job.cloud.value(job.name);
        auto& local = job.localItem;
        const auto& cloud = job.cloudItem;
        const bool hasLocal = !local.source.isEmpty();
        const bool hasCloud = !cloud.handle.isEmpty();
        const bool destinationOnly = job.camera && job.baseline.contains(job.relative) && !hasCloud;
        if (local.ambiguous || cloud.ambiguous || destinationOnly ||
            (hasLocal && hasCloud && local.directory != cloud.directory)) {
            addConflict(job,syncConflicts_);
            continue;
        }
        if (job.camera && hasCloud) {
            const auto known = job.baseline.value(job.relative).toObject();
            if (cloud.directory || (known.isEmpty() && hasLocal) ||
                (!known.isEmpty() && known.value("cloud").toString() != cloud.handle))
                addConflict(job,syncConflicts_);
            else logSyncItem(job,QStringLiteral("skip-backed-up"));
            continue;
        }
        if (local.directory || cloud.directory) {
            if (hasLocal && !hasCloud) {
                if(job.downloadOnly) { logSyncItem(job,QStringLiteral("skip-local"));continue; }
                job.action = FolderSync::CreateFolder;
                QByteArray frame = "SYNC-FOLDER " + job.current.cloud.toLatin1() + " " +
                    job.name.toUtf8().toHex() + "\n";
                send(frame,SyncWriteReply,40000);
                return;
            }
            const auto path = QDir(job.root).filePath(job.relative);
            if (exactDirectory(path,!hasLocal))
                job.pendingFolders.enqueue(FolderSync::Place{cloud.handle,job.relative});
            else addConflict(job,syncConflicts_);
            continue;
        }
        const auto old = job.baseline.value(job.relative).toObject();
        QString sourceStamp;
        if (hasLocal) local.localHash = fileHash(local.source,&sourceStamp);
        if ((hasLocal && local.localHash.isEmpty()) || cloud.bytes > mf::download::maxSavedBytes ||
            (old.isEmpty() && job.baseline.size() >= syncEntryLimit)) {
            addConflict(job,syncConflicts_);
            continue;
        }
        const bool localChanged = QString::fromLatin1(local.localHash) != old.value("local").toString();
        const bool cloudChanged = cloud.handle != old.value("cloud").toString();
        auto decision = job.uploadOnly ?
            mf::sync::backup(hasCloud,!old.isEmpty(),localChanged,cloudChanged) :
            mf::sync::decide(hasLocal,hasCloud,!old.isEmpty(),localChanged,cloudChanged,job.camera);
        if(job.downloadOnly){
            if(!hasCloud) { logSyncItem(job,QStringLiteral("skip-local"));continue; }
            if(!hasLocal)decision=mf::sync::Decision::Download;
            else if(decision==mf::sync::Decision::Upload)decision=mf::sync::Decision::Conflict;
        }
        if(job.oneShot&&decision==mf::sync::Decision::Upload&&hasCloud)decision=mf::sync::Decision::Conflict;
        if(job.oneShot&&decision==mf::sync::Decision::Download&&hasLocal)decision=mf::sync::Decision::Conflict;
        if(job.oneShot&&job.uploadOnly&&decision==mf::sync::Decision::Compare&&hasLocal&&hasCloud&&
           local.bytes==cloud.bytes&&!sourceStamp.isEmpty()){
            QByteArray check="CHECK-QUEUED-PUT "+job.current.cloud.toLatin1()+' '+job.name.toUtf8().toHex()+' '+
                QByteArray::number(local.bytes)+' '+QFile::encodeName(local.source).toHex()+' '+sourceStamp.toLatin1()+'\n';
            job.action=FolderSync::CheckUpload;
            send(check,QueueUploadCheckReply,630000);
            return;
        }
        job.preserveLocal = false;
        job.preserveSibling = false;
        if (pendingResolution_.value("path").toString() == job.relative &&
            pendingResolution_.value("rule").toString() == job.ruleId) {
            const auto resolution = pendingResolution_;
            pendingResolution_.clear();
            if (cloud.handle != resolution.value("cloud").toString() ||
                local.localHash != resolution.value("localHash").toByteArray()) {
                addConflict(job,syncConflicts_);
                continue;
            }
            if (resolution.value("choice").toInt() == 2) {
                if (!hasLocal && hasCloud && !old.isEmpty() && !cloudChanged) {
                    const auto target = QDir(job.root).filePath(job.relative);
                    if (exactDirectory(QFileInfo(target).absolutePath(),false) &&
                        !QFileInfo::exists(target) && !QFileInfo(target).isSymLink()) {
                        job.action = FolderSync::TrashCloud;
                        QByteArray frame = "SYNC-TRASH " + job.current.cloud.toLatin1() + ' ' +
                            cloud.handle.toLatin1() + ' ' + job.name.toUtf8().toHex() + ' ' +
                            QByteArray::number(cloud.bytes) + '\n';
                        send(frame,SyncWriteReply,40000);
                        return;
                    }
                } else if (hasLocal && !hasCloud && !old.isEmpty() && !localChanged) {
                    const auto downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
                    const auto from = QFile::encodeName(local.source);
                    const auto to = QFile::encodeName(QDir(downloads).filePath(job.name));
                    if (exactDirectory(downloads,false) && fileHash(local.source) == local.localHash &&
                        !syscall(SYS_renameat2,AT_FDCWD,from.constData(),AT_FDCWD,to.constData(),RENAME_NOREPLACE)) {
                        job.baseline.remove(job.relative);
                        ++job.transferred;
                        logSyncItem(job,QStringLiteral("local-removed"));
                        continue;
                    }
                }
                rememberConflictCandidate();
                addConflict(job,syncConflicts_);
                continue;
            }
            const auto choice=resolution.value("choice").toInt();
            const bool useLocal = choice==0;
            decision = useLocal ? mf::sync::Decision::Upload : mf::sync::Decision::Download;
            job.preserveLocal = !useLocal;
            job.preserveSibling = choice==3;
        }
        if (decision == mf::sync::Decision::Conflict) {
            rememberConflictCandidate();
            addConflict(job,syncConflicts_);
            continue;
        }
        if (decision == mf::sync::Decision::None) {
            logSyncItem(job,QStringLiteral("skip-unchanged"));
            continue;
        }
        const auto cache = QFile::encodeName(cache_->path()).toStdString();
        if (decision == mf::sync::Decision::Upload) {
            const QFileInfo file(local.source);
            if (job.camera && file.lastModified().secsTo(QDateTime::currentDateTime()) < 30) {
                logSyncItem(job,QStringLiteral("skip-recent"));
                continue;
            }
            const bool resume=local.bytes&&offline_.accepts(accountIdentity_)&&prefs_.resumeQueuedUploads();
            if(resume||local.bytes>mf::download::maxBytes){
                const auto replacing=hasCloud?cloud.handle:QStringLiteral("-");
                auto frame=prepareLargeUpload(local.source,job.current.cloud,job.name,local.bytes,sourceStamp,replacing,resume);
                const QJsonObject transfer{{"kind","upload"},{"folder",job.current.cloud},{"name",job.name},
                    {"path",local.source},{"bytes",QString::number(local.bytes)},{"stamp",sourceStamp},
                    {"hash",QString::fromLatin1(local.localHash)},{"replacing",replacing}};
                if(frame.isEmpty()||(resume&&!loadUploadProgress(transfer))){
                    savedUploadStage_.reset();
                    clearProgress();
                    addConflict(job,syncConflicts_);
                    continue;
                }
                if(!guardFolderUpload(frame)){
                    finishUploadProgress(false);
                    savedUploadStage_.reset();
                    clearProgress();
                    return;
                }
                job.action=FolderSync::Upload;
                send(frame,SyncWriteReply,3630000);
                return;
            }
            std::uint64_t bytes = 0;
            const auto payload = QDir(cache_->path()).filePath(QString::fromLatin1(mf::upload::payload));
            if (!exactDirectory(file.absolutePath(),false) ||
                !mf::upload::stage(QFile::encodeName(file.absolutePath()).toStdString(),
                                   QFile::encodeName(job.name).toStdString(),cache,bytes)) {
                addConflict(job,syncConflicts_);
                continue;
            }
            if (fileHash(payload) != local.localHash || !prepareProgress(bytes)) {
                if (!QFile::remove(payload)) { stop(tr("Could not clear sync staging.")); return; }
                addConflict(job,syncConflicts_);
                continue;
            }
            QByteArray frame="SYNC-PUT "+job.current.cloud.toLatin1()+' '+
                (hasCloud?cloud.handle.toLatin1():QByteArray("-"))+' '+job.name.toUtf8().toHex()+' '+
                QByteArray::number(qulonglong(bytes))+'\n';
            if(!guardFolderUpload(frame)){
                QFile::remove(payload);
                clearProgress();
                return;
            }
            job.action = FolderSync::Upload;
            send(frame,SyncWriteReply,630000);
            return;
        }
        job.action = decision == mf::sync::Decision::Compare ? FolderSync::Compare : FolderSync::Download;
        const bool resume=cloud.bytes&&prefs_.resumeQueuedDownloads()&&(!job.oneShot||!job.copyCheckpoint.value("cloud").isUndefined());
        if(resume||cloud.bytes>mf::download::maxBytes){
            const auto directory=QFileInfo(QDir(job.root).filePath(job.relative)).absolutePath();
            const bool prepared=resume?prepareResumableDownload(directory,cloud.handle,job.name,cloud.bytes):
                prepareLargeDownload(directory,cloud.bytes);
            if(!prepared){
                addConflict(job,syncConflicts_);
                continue;
            }
            const auto stage=resume?resumedDownloadStage_:savedDownloadStage_->path();
            QByteArray frame=QByteArray(resume?"SYNC-RESUME-GET ":"SYNC-GET-LARGE ")+
                job.current.cloud.toLatin1()+' '+cloud.handle.toLatin1()+' '+
                QByteArray::number(cloud.bytes)+' '+job.name.toUtf8().toHex()+' '+
                QFile::encodeName(stage).toHex()+'\n';
            send(frame,DownloadReply,3630000);
            return;
        }
        if (!prepareProgress(cloud.bytes)) {
            addConflict(job,syncConflicts_);
            continue;
        }
        QByteArray frame = "SYNC-GET " + job.current.cloud.toLatin1() + " " + cloud.handle.toLatin1() +
            " " + QByteArray::number(qulonglong(cloud.bytes)) + "\n";
        send(frame,DownloadReply,630000);
        return;
    }
    syncPairNextFolder();
}

void LiveAccount::syncPairDownloaded(bool success)
{
    auto& job = *folderSync_;
    const auto largeStage=std::move(savedDownloadStage_);
    const auto checkpoint=resumedDownloadStage_;
    resumedDownloadStage_.clear();
    if (!success) {
        addConflict(job,syncConflicts_);
        syncPairNextItem();
        return;
    }
    const auto stage=!checkpoint.isEmpty()?checkpoint:largeStage?largeStage->path():cache_->path();
    const auto source=QDir(stage).filePath(QString::fromLatin1(mf::download::payload));
    const auto hash = fileHash(source);
    const auto target = QDir(job.root).filePath(job.relative);
    const QFileInfo info(target);
    bool confirmed = false;
    if (!hash.isEmpty() && job.localItem.localHash == hash) {
        confirmed = fileHash(target) == hash;
    } else if (!hash.isEmpty() && job.action == FolderSync::Download &&
               exactDirectory(info.absolutePath(),false)) {
        if (job.localItem.source.isEmpty()) {
            confirmed = (largeStage||!checkpoint.isEmpty())?publishLargeDownload(stage,info.absolutePath(),info.fileName(),
                                                       job.cloudItem.bytes)==mf::download::Save::Complete:
                mf::download::publish(QFile::encodeName(source).toStdString(),
                QFile::encodeName(info.absolutePath()).toStdString(),QFile::encodeName(info.fileName()).toStdString(),
                job.cloudItem.bytes) == mf::download::Save::Complete;
        } else {
            bool preserved = true;
            if (job.preserveLocal) {
                const auto directory=job.preserveSibling?info.absolutePath():
                    QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
                auto name = job.name;
                if(job.preserveSibling){
                    const auto suffix=info.suffix();
                    const auto extension=suffix.isEmpty()?QString():QLatin1Char('.')+suffix;
                    const auto tag=QStringLiteral(" (local %1)").arg(QString::fromLatin1(job.localItem.localHash.left(12)));
                    name=info.completeBaseName()+tag+extension;
                    if(!safeName(name))name=QStringLiteral("Local copy")+tag+extension;
                }
                if(job.localItem.bytes>mf::download::maxBytes){
                    QTemporaryDir stage(QDir(directory).filePath(QStringLiteral(".megafish-save-XXXXXX")));
                    const auto staged=QDir(stage.path()).filePath(QString::fromLatin1(mf::download::payload));
                    const bool existing=job.preserveSibling&&fileHash(QDir(directory).filePath(name))==job.localItem.localHash;
                    preserved=existing||(exactDirectory(directory,false)&&stage.isValid()&&
                        replaceLocalFile(target,staged,{})&&fileHash(staged)==job.localItem.localHash&&
                        publishLargeDownload(stage.path(),directory,name,job.localItem.bytes)==mf::download::Save::Complete);
                }else{
                    const auto ram = privateRamDirectory();
                    std::uint64_t stagedBytes = 0;
                    preserved = ram && exactDirectory(directory,false) &&
                        mf::upload::stage(QFile::encodeName(info.absolutePath()).toStdString(),
                            QFile::encodeName(info.fileName()).toStdString(),
                            QFile::encodeName(ram->path()).toStdString(), stagedBytes);
                    if (preserved) {
                        const auto staged = QDir(ram->path()).filePath(QString::fromLatin1(mf::upload::payload));
                        const auto stagedHash=fileHash(staged);
                        preserved=stagedHash==job.localItem.localHash &&
                            ((job.preserveSibling&&fileHash(QDir(directory).filePath(name))==stagedHash) ||
                             publishDownload(staged,directory,name,stagedBytes,!job.preserveSibling)==mf::download::Save::Complete);
                    }
                }
            }
            confirmed = preserved && replaceLocalFile(source,target,job.localItem.localHash);
        }
        if (confirmed) {
            ++job.transferred;
            logSyncItem(job,QStringLiteral("downloaded"));
        }
    }
    if (confirmed) rememberRevision(job,hash,job.cloudItem.handle);
    else { rememberConflictCandidate(); addConflict(job,syncConflicts_); }
    if ((checkpoint.isEmpty()||confirmed)&&!QFile::remove(source)) {
        stop(tr("Could not clear private sync download staging."));
        return;
    }
    if(!checkpoint.isEmpty()&&confirmed)QDir().rmdir(checkpoint);
    syncPairNextItem();
}

void LiveAccount::syncPairWrite(const QString& resultId)
{
    auto& job = *folderSync_;
    if(job.action==FolderSync::CreateRoot){
        if(resultId.isEmpty()){
            endFolderSync(tr("Could not create the cloud folder. Check for an existing item with the same name."));
            return;
        }
        if(!saveFolderCopyRoot(resultId)){
            endFolderSync(tr("Could not save the protected transfer queue."));
            return;
        }
        job.pendingFolders.enqueue(FolderSync::Place{resultId,QString()});
        status_=tr("Copying the folder to MEGA…");
        syncPairNextFolder();
        return;
    }
    if (job.action == FolderSync::Upload) {
        guardedFolderUpload_=false;
        finishUploadProgress(!resultId.isEmpty());
        if (!clearUploadSnapshot()) {
            stop(tr("Could not clear private sync upload staging."));
            return;
        }
        clearProgress();
        if (!resultId.isEmpty()) {
            auto pending=job.copyCheckpoint.value("pending").toObject();
            pending.remove(job.relative);
            job.copyCheckpoint.insert("pending",pending);
            rememberRevision(job,job.localItem.localHash,resultId);
            ++job.transferred;
            logSyncItem(job,QStringLiteral("uploaded"));
        }
    } else if (job.action == FolderSync::CreateFolder && !resultId.isEmpty()) {
        job.pendingFolders.enqueue(FolderSync::Place{resultId,job.relative});
    }
    if (job.action == FolderSync::TrashCloud && resultId == job.cloudItem.handle) {
        job.baseline.remove(job.relative);
        ++job.transferred;
        logSyncItem(job,QStringLiteral("trashed"));
    }
    if (resultId.isEmpty()) {
        logSyncItem(job,QStringLiteral("transfer-refused"));
        rememberConflictCandidate();
        addConflict(job,syncConflicts_);
    }
    syncPairNextItem();
}

bool LiveAccount::handleFolderUploadCheck(bool exited)
{
    if(expected_!=QueueUploadCheckReply||!folderSync_||folderSync_->action!=FolderSync::CheckUpload)return false;
    const QByteArray match("UPLOAD-MATCH\n"), unconfirmed("UPLOAD-UNCONFIRMED\n");
    if(exited||(!match.startsWith(output_)&&!unconfirmed.startsWith(output_))){
        stop(tr("Unexpected queued upload reply."));
        return true;
    }
    if(output_!=match&&output_!=unconfirmed)return true;
    auto& job=*folderSync_;
    if(output_==match){
        rememberRevision(job,job.localItem.localHash,job.cloudItem.handle);
        auto pending=job.copyCheckpoint.value("pending").toObject();
        pending.remove(job.relative);
        job.copyCheckpoint.insert("pending",pending);
    }else addConflict(job,syncConflicts_);
    deadline_.stop();
    expected_=None;
    wipe(output_);
    syncPairNextItem();
    return true;
}

bool LiveAccount::handleSyncReply(bool exited)
{
    if (expected_ != SyncPageReply && expected_ != SyncWriteReply) return false;
    if (exited || !folderSync_) {
        stop(tr("Unexpected sync reply."));
        return true;
    }
    if (expected_ == SyncPageReply) {
        const auto result = mf::inspectReply("DRIVE-PAGE",output_.toStdString(),started_,false);
        if (result == mf::Reply::Wait) return true;
        deadline_.stop();
        expected_ = None;
        syncPairReadPage();
        return true;
    }
    if (output_.size() <= 64 && !output_.endsWith('\n')) return true;
    deadline_.stop();
    expected_ = None;
    const auto line = output_.trimmed();
    wipe(output_);
    if (line == "SYNC-REFUSED") syncPairWrite(QString());
    else if (line.startsWith("SYNC-OK ") && mf::drive::id(line.mid(8).toStdString()))
        syncPairWrite(QString::fromLatin1(line.mid(8)));
    else stop(tr("Cloud sync change could not be confirmed. Inspect both copies before retrying."));
    return true;
}

void LiveAccount::endFolderSync(const QString& message, bool restorePage)
{
    if (!folderSync_) return;
    auto job = std::move(folderSync_);
    guardedFolderUpload_=false;
    pendingResolution_.clear();
    const bool paused=syncPauseRequested_||cancelRequested_;
    syncPauseRequested_ = false;
    scheduledSyncRunning_ = false;
    bool saved=true;
    if(job->oneShot&&job->copyCheckpoint.contains("cloud")&&offline_.accepts(accountIdentity_)){
        if(job->completed&&job->conflicts==0)saved=offline_.setFolderCopy(accountIdentity_,QJsonObject());
        else {
            job->copyCheckpoint.insert("baseline",job->baseline);
            job->copyCheckpoint.insert("auto",!paused&&!job->completed&&(job->interrupted||!transferNetworkReady()));
            saved=offline_.setFolderCopy(accountIdentity_,job->copyCheckpoint);
        }
    }
    if (!job->oneShot && offline_.accepts(accountIdentity_)) {
        job->rule.insert("baseline",job->baseline);
        auto history=job->rule.value("history").toArray();
        auto activity=job->activity;
        auto packed=qCompress(QJsonDocument(activity).toJson(QJsonDocument::Compact),6).toBase64();
        while (packed.size()>syncJournalStoredLimit && !activity.isEmpty()) {
            const int drop=qMax(1,activity.size()/4);
            for(int i=0;i<drop;++i)activity.removeAt(activity.size()-1);
            job->activityOmitted+=drop;
            packed=qCompress(QJsonDocument(activity).toJson(QJsonDocument::Compact),6).toBase64();
        }
        history.prepend(QJsonObject{{"when",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
            {"transferred",job->transferred},{"conflicts",job->conflicts},{"complete",job->completed},
            {"activity",QString::fromLatin1(packed)},{"counts",job->activityCounts},{"omitted",job->activityOmitted},
            {"summary",job->completed?QString():message.left(256)}});
        while(history.size()>1&&(history.size()>12||QJsonDocument(history).toJson(QJsonDocument::Compact).size()>syncJournalStoredLimit))
            history.removeAt(history.size()-1);
        job->rule.insert("history",history);
        saved=savePairRule(job->ruleId,job->rule);
    }
    if((!backgroundSyncMode()||unattendedWatch_)&&job->completed&&!job->oneShot&&
       prefs_.automaticSync()&&offline_.accepts(accountIdentity_)){
        syncWatchCandidates_.insert(job->ruleId,job->localWatchPaths);
        rebuildSyncWatches(offline_.syncRules());
    }
    if(backgroundSyncMode()){
        if(!saved){
            QTimer::singleShot(0,this,[this]{finishUnattended(false);});
            return;
        }
        if(job->completed){
            ++unattendedCompleted_;
            if(unattendedWatch_)qInfo("DRIVEFISH_UNATTENDED_SYNC_COMPLETE %d",unattendedCompleted_);
        }
        QTimer::singleShot(0,this,&LiveAccount::advanceUnattended);
        return;
    }
    if (restorePage) restoreSyncView();
    if (!saved) append(tr("Could not save the sync checkpoint and history."));
    else if (!message.isEmpty()) append(message);
    if (!deviceUploadDestination_.isEmpty()) {
        if (!saved || paused || !job->completed || job->conflicts) stopDeviceUpload();
        else if (!busy()) QTimer::singleShot(0,this,&LiveAccount::advanceDeviceUpload);
    }
}

void LiveAccount::restoreSyncView()
{
    if (!syncViewNeedsRestore_ || !active() || busy()) return;
    syncViewNeedsRestore_ = false;
    if (viewMode_.isEmpty()) requestFolder(id_.isEmpty() ? QStringLiteral("ROOT") : id_,offset_);
    else requestView(viewMode_,viewTerm_,offset_);
}

bool LiveAccount::wifiAvailable() const
{
#ifndef QT_NO_BEARERMANAGEMENT
    const auto connection = networkConfigurations_.defaultConfiguration();
    return connection.isValid() && connection.state().testFlag(QNetworkConfiguration::Active) &&
        connection.bearerType() == QNetworkConfiguration::BearerWLAN;
#else
    return false;
#endif
}

void LiveAccount::clearSyncWatches()
{
    syncChangeTimer_.stop();
    auto paths=syncWatcher_.directories()+syncWatcher_.files();
    if(!paths.isEmpty())syncWatcher_.removePaths(paths);
    syncWatchCandidates_.clear();
    syncWatchRules_.clear();
    dueLocalChanges_.clear();
}

void LiveAccount::rebuildSyncWatches(const QJsonObject& rules)
{
    constexpr int maxWatchedPaths=768;
    QHash<QString,QSet<QString>> next;
    for(auto rule=rules.begin();rule!=rules.end();++rule){
        const auto config=rule.value().toObject();
        if(config.value("paused").toBool()||config.value("downloadOnly").toBool())continue;
        const bool camera=config.value("camera").toBool();
        const auto roots=camera?cameraDirectories(config.value("cameraSource").toString()):QStringList{syncRoot(config)};
        for(const auto& path:roots)
            if(exactDirectory(path,false))next[path].insert(rule.key());
    }
    for(auto rule=syncWatchCandidates_.begin();rule!=syncWatchCandidates_.end();){
        const auto config=rules.value(rule.key()).toObject();
        if(config.isEmpty()||config.value("paused").toBool()||config.value("downloadOnly").toBool()){
            dueLocalChanges_.remove(rule.key());
            rule=syncWatchCandidates_.erase(rule);
            continue;
        }
        const auto root=syncRoot(config);
        if(!config.value("camera").toBool()){
            for(const auto& path:rule.value()){
                if(next.size()>=maxWatchedPaths)break;
                if(!root.isEmpty()&&(path==root||path.startsWith(root+QLatin1Char('/')))&&
                   QFileInfo(path).canonicalFilePath()==path)next[path].insert(rule.key());
            }
        }
        ++rule;
    }
    const auto current=QSet<QString>::fromList(syncWatcher_.directories()+syncWatcher_.files());
    QStringList add,remove;
    for(const auto& path:current)if(!next.contains(path))remove.append(path);
    for(auto path=next.begin();path!=next.end();++path)
        if(!current.contains(path.key()))add.append(path.key());
    if(!remove.isEmpty())syncWatcher_.removePaths(remove);
    if(!add.isEmpty())syncWatcher_.addPaths(add);
    syncWatchRules_=std::move(next);
}

void LiveAccount::noteLocalSyncChange(const QString& path)
{
    if(!prefs_.automaticSync()||!syncAllowed()||!offline_.accepts(accountIdentity_))return;
    const auto watch=syncWatchRules_.value(path);
    const auto rules=offline_.syncRules();
    const auto now=syncChangeClock_.elapsed();
    int nextDelay=35000;
    for(const auto& id:watch){
        if(folderSync_&&folderSync_->ruleId==id)continue;
        const auto rule=rules.value(id).toObject();
        if(rule.isEmpty()||rule.value("paused").toBool())continue;
        const int quiet=rule.value("camera").toBool()?35000:6000;
        dueLocalChanges_.insert(id,now+quiet);
        nextDelay=qMin(nextDelay,quiet);
    }
    if(!dueLocalChanges_.isEmpty()&&(!syncChangeTimer_.isActive()||nextDelay<syncChangeTimer_.remainingTime()))
        syncChangeTimer_.start(nextDelay);
}

void LiveAccount::noteRemoteSyncChange()
{
    if(!cache_||!prefs_.automaticSync()||!syncAllowed()||busy()||!offline_.accepts(accountIdentity_))return;
    const auto marker=mf::progress::path(QFile::encodeName(cache_->path()).toStdString(),mf::progress::remoteChanges);
    if(unlink(marker.c_str()))return;
    const auto rules=offline_.syncRules();
    const auto due=syncChangeClock_.elapsed()+6000;
    for(auto rule=rules.begin();rule!=rules.end();++rule){
        const auto config=rule.value().toObject();
        if(config.value("paused").toBool()||config.value("camera").toBool()||config.value("uploadOnly").toBool())continue;
        if(!dueLocalChanges_.contains(rule.key()))dueLocalChanges_.insert(rule.key(),due);
    }
    if(!dueLocalChanges_.isEmpty()&&!syncChangeTimer_.isActive())syncChangeTimer_.start(6000);
}

void LiveAccount::scheduledSync()
{
    if (backgroundSyncMode() || !prefs_.automaticSync() || !canStartSync() || sharedUpload_) return;
    const bool wifi = wifiAvailable();
    if (prefs_.syncWifiOnly() && !wifi) return;
    const auto now=QDateTime::currentMSecsSinceEpoch();
    const auto monotonic=syncChangeClock_.elapsed();
    const auto rules=offline_.syncRules();
    rebuildSyncWatches(rules);
    int delay=0;
    for(auto it=rules.begin();it!=rules.end();++it){
        const auto rule=it.value().toObject();
        if(rule.value("paused").toBool()||(!wifi&&rule.value("wifiOnly").toBool())||
           (rule.value("camera").toBool()&&rule.value("chargingOnly").toBool()&&!chargerOn_))continue;
        const auto last=qMax(rule.value("updated").toString().toLongLong(),offlineAttempts_.value(it.key()));
        const auto due=dueLocalChanges_.value(it.key(),-1);
        if(due>monotonic){
            const auto pending=int(due-monotonic);
            delay=delay?qMin(delay,pending):pending;
        }
        if((due>=0&&due<=monotonic)||now-last>=qint64(syncMinutes(rule))*60000){
            scheduledSyncRunning_ = true;
            runSyncPair(it.key());
            if (!syncing()) scheduledSyncRunning_ = false;
            return;
        }
    }
    if(delay)syncChangeTimer_.start(delay);
    scheduledSyncRunning_ = true;
    syncDueOffline();
    if (!syncing()) scheduledSyncRunning_ = false;
}

void LiveAccount::pauseCurrentSync()
{
    if (!active() || !syncing()) return;
    syncPauseRequested_ = true;
    append(tr("Stopping after the current operation…"));
}
