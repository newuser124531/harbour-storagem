// Transfer jobs are metadata in the encrypted, account-bound offline catalogue.
QVariantList LiveAccount::transferQueue() const
{
    return offlineReady() && offline_.accepts(accountIdentity_) ?
        offline_.transferQueue().toVariantList() : QVariantList();
}
QString LiveAccount::transferSize(const QString& bytes) const
{
    bool ok=false;
    const auto amount=bytes.toULongLong(&ok);
    return ok?storageSize(amount):QString();
}

bool LiveAccount::saveTransferQueue(const QJsonArray& jobs)
{
    if (offline_.setTransferQueue(accountIdentity_, jobs)) {
        if (jobs.isEmpty()) queueReconnectAccount_.clear();
        return true;
    }
    append(tr("Could not save the protected transfer queue."));
    return false;
}

QByteArray LiveAccount::uploadProgressId(const QJsonObject& job)const
{
    if(job.value("kind")!="upload"||accountIdentity_.isEmpty())return {};
    QJsonArray identity{accountIdentity_,job.value("folder"),job.value("name"),job.value("path"),
        job.value("bytes"),job.value("hash"),job.value("stamp")};
    if(job.contains("replacing"))identity.append(job.value("replacing"));
    // Keep the format tag so existing encrypted upload checkpoints still match.
    return QCryptographicHash::hash("MegaFish upload v1\n"+QJsonDocument(identity).toJson(QJsonDocument::Compact),
                                    QCryptographicHash::Sha256);
}

bool LiveAccount::loadUploadProgress(const QJsonObject& job)
{
    const auto id=uploadProgressId(job);
    if(!loadUploadCheckpoint(id,-1))return false;
    uploadProgressId_=id;
    return true;
}

bool LiveAccount::loadUploadCheckpoint(const QByteArray& id,int slot)
{
    if(id.isEmpty()||!cache_||!offline_.accepts(accountIdentity_))return false;
    const QDir root(cache_->path());
    const auto input=root.filePath(QString::fromStdString(mf::uploadCheckpoint::leaf(mf::uploadCheckpoint::input,slot)));
    const auto output=root.filePath(QString::fromStdString(mf::uploadCheckpoint::leaf(mf::uploadCheckpoint::output,slot)));
    QFile::remove(input);
    QFile::remove(output);
    auto data=offline_.uploadCheckpoint(id);
    bool ok=true;
    if(!data.isEmpty()){
        QSaveFile file(input);
        file.setDirectWriteFallback(false);
        ok=file.open(QIODevice::WriteOnly)&&file.setPermissions(QFileDevice::ReadOwner|QFileDevice::WriteOwner)&&
            file.write(data)==data.size()&&file.commit();
        wipe(data);
    }
    return ok;
}

void LiveAccount::keepUploadProgress()
{
    keepUploadCheckpoint(uploadProgressId_,-1);
    for(int i=0;i<queueBatchUploadIds_.size();++i)keepUploadCheckpoint(queueBatchUploadIds_.at(i),i);
}

void LiveAccount::keepUploadCheckpoint(const QByteArray& id,int slot)
{
    if(id.isEmpty()||!cache_||!offline_.accepts(accountIdentity_))return;
    const auto leaf=mf::uploadCheckpoint::leaf(mf::uploadCheckpoint::output,slot);
    const auto path=QDir(cache_->path()).filePath(QString::fromStdString(leaf));
    const auto claimed=path+QStringLiteral(".save");
    if(!QFile::rename(path,claimed))return;
    std::string data;
    if(mf::uploadCheckpoint::read(QFile::encodeName(claimed).toStdString(),data)){
        auto checkpoint=QByteArray(data.data(),int(data.size()));
        offline_.saveUploadCheckpoint(id,checkpoint);
        wipe(checkpoint);
    }
    if(!data.empty())mf::wipe(&data[0],data.size());
    QFile::remove(claimed);
}

void LiveAccount::finishUploadProgress(bool success)
{
    if(uploadProgressId_.isEmpty())return;
    if(success)offline_.removeUploadCheckpoint(uploadProgressId_);
    else keepUploadProgress();
    uploadProgressId_.clear();
}

namespace {
QString queuedDownloadDirectory(const QJsonObject& job)
{
    return job.contains("destination")?job.value("destination").toString():
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
}
}

void LiveAccount::queueDownloads(const QStringList& ids)
{
    if (!canMutate() || ids.isEmpty() || !offlineReady() || queueRunning_) return;
    const auto destination=downloadDestination();
    if (!approvedDeviceDirectory(destination)) {
        append(tr("The default download folder is unavailable."));
        return;
    }
    auto jobs = offline_.transferQueue();
    const auto originalSize = jobs.size();
    QSet<QString> queued;
    queued.reserve(OfflineVault::queueLimit);
    for (const auto& job : jobs)
        queued.insert(job.toObject().value("id").toString());
    for (const auto& value : selectedBrowserEntries(ids)) {
        const auto row = value.toMap();
        const auto id = row.value("id").toString();
        const auto name = row.value("name").toString();
        if (queued.contains(id) || !row.value("canDownload").toBool() || !safeName(name)) continue;
        if (jobs.size() >= OfflineVault::queueLimit) {
            append(tr("The protected queue holds up to %1 items. Reduce the selection or run the queue.").arg(OfflineVault::queueLimit));
            return;
        }
        jobs.append(QJsonObject{{"kind", "download"}, {"folder", id_}, {"folderName", title_}, {"id", id},
            {"name", name}, {"bytes", row.value("bytes").toString()}, {"destination",destination}});
        queued.insert(id);
    }
    const int added = jobs.size() - originalSize;
    if (!added) {
        append(tr("No eligible new files selected. Select files of up to 8 GiB."));
        return;
    }
    if (saveTransferQueue(jobs)) append(tr("%1 file(s) added to Transfers.").arg(added));
}

void LiveAccount::queueUpload(const QString& filename)
{
    if (!safeName(filename)) return;
    const auto directory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!directory.isEmpty()) queueDeviceUploads(QStringList{QDir(directory).filePath(filename)}, id_);
}

bool LiveAccount::queueDeviceUploads(const QStringList& paths,const QString& folderId)
{
    if (!canMutate() || folderId != id_ || !offlineReady() || queueRunning_ ||
        paths.isEmpty()) return false;
    auto jobs = offline_.transferQueue();
    if (paths.size() > OfflineVault::queueLimit - jobs.size()) {
        append(tr("The protected queue holds up to %1 items. Reduce the selection or run the queue.").arg(OfflineVault::queueLimit));
        return false;
    }
    QSet<QString> queuedNames;
    for (const auto& value : jobs) {
        const auto job = value.toObject();
        if (job.value("kind") == "upload" && job.value("folder") == folderId)
            queuedNames.insert(job.value("name").toString());
    }
    for (const auto& input : paths) {
        const auto path = readableDeviceFile(input);
        const QFileInfo file(path);
        if (path.isEmpty() || path.size() > 4096) {
            append(tr("Choose readable files of up to 8 GiB."));
            return false;
        }
        const auto filename = file.fileName();
        if (queuedNames.contains(filename)) {
            append(tr("A file with that name is already queued for this folder."));
            return false;
        }
        queuedNames.insert(filename);
        QJsonObject job{{"kind","upload"},{"folder",id_},{"folderName",title_},{"name",filename},
            {"path",path},{"bytes",QString::number(file.size())}};
        if(file.size()>qint64(mf::download::maxBytes)){
            const auto stamp=largeUploadStamp(path,quint64(file.size()));
            if(stamp.isEmpty()){
                append(tr("A large local file changed or could not be read."));
                return false;
            }
            job.insert("stamp",stamp);
        }else{
            const auto hash=fileHash(path);
            if(hash.isEmpty()){
                append(tr("A local file changed or could not be read."));
                return false;
            }
            job.insert("hash",QString::fromLatin1(hash));
        }
        jobs.append(job);
    }
    if (!saveTransferQueue(jobs)) return false;
    append(tr("%n file(s) added to Transfers.", nullptr, paths.size()));
    return true;
}

void LiveAccount::removeQueuedTransfer(int index)
{
    if (!active() || queueRunning_ || !offlineReady()) return;
    auto jobs = offline_.transferQueue();
    if (index < 0 || index >= jobs.size()) return;
    const auto removed=jobs.at(index).toObject();
    jobs.removeAt(index);
    if(saveTransferQueue(jobs)){
        offline_.removeUploadCheckpoint(uploadProgressId(removed));
        emit changed();
    }
}

void LiveAccount::discardQueuedDownloadProgress(int index)
{
    if(!canSync()||queueRunning_)return;
    const auto jobs=offline_.transferQueue();
    if(index<0||index>=jobs.size())return;
    const auto row=jobs.at(index).toObject();
    if(row.value("kind")!="download")return;
    const auto directory=queuedDownloadDirectory(row);
    discardCheckpoint(downloadCheckpoint(directory,row.value("id").toString(),row.value("name").toString(),
                                         row.value("bytes").toString().toULongLong()));
}

bool LiveAccount::moveQueuedTransfer(int index,int destination)
{
    if (!active() || queueRunning_ || !offlineReady()) return false;
    auto jobs=offline_.transferQueue();
    if(index<0||index>=jobs.size()||destination<0||destination>=jobs.size())return false;
    if(index==destination)return true;
    const auto job=jobs.at(index);
    jobs.removeAt(index);
    jobs.insert(destination,job);
    if(!saveTransferQueue(jobs))return false;
    emit changed();
    return true;
}

bool LiveAccount::transferNetworkReady() const
{
#ifndef QT_NO_BEARERMANAGEMENT
    return prefs_.wifiTransfers()?wifiAvailable():networkConfigurations_.isOnline();
#else
    return !prefs_.wifiTransfers();
#endif
}

bool LiveAccount::queueWaitingForNetwork() const
{
    return !queueRunning_&&(!queueReconnectAccount_.isEmpty()||
        (offlineReady()&&offline_.accepts(accountIdentity_)&&offline_.transferReconnect()));
}

bool LiveAccount::setQueueReconnect(bool waiting)
{
    const auto account=accountIdentity_.isEmpty()&&!waiting?queueReconnectAccount_:accountIdentity_;
    if (account.isEmpty()||!offline_.accepts(account)||!offline_.setTransferReconnect(account,waiting)) return false;
    queueReconnectAccount_=waiting?account:QString();
    return true;
}

void LiveAccount::reconnectTransferQueue()
{
    if (!queueWaitingForNetwork() || !foreground() || screenOff_ || touchLocked_ || !transferNetworkReady())
        return;
    if (!accountIdentity_.isEmpty() && !queueReconnectAccount_.isEmpty() && queueReconnectAccount_!=accountIdentity_) {
        queueReconnectAccount_.clear();
        emit changed();
        return;
    }
    if (idle() && remembered_.hasRecord()) {
        restoreSilently();
        return;
    }
    if (canSync() && !queueRunning_ && !sharedUpload_) startTransferQueue(true);
}

void LiveAccount::runTransferQueue()
{
    startTransferQueue(false);
}

bool LiveAccount::endTransferQueue(bool waiting)
{
    queueRunning_=false;
    queueAdmissionStamps_.clear();
    return setQueueReconnect(waiting);
}

void LiveAccount::startTransferQueue(bool automatic)
{
    if (!canSync() || sharedUpload_ || !cache_ || queueRunning_ || offline_.transferQueue().isEmpty())
        return;
    if (!setQueueReconnect(true)) {
        append(tr("Could not save the protected transfer queue."));
        return;
    }
    queueReconnectAttempted_=automatic;
    queueRunning_ = true;
    queuePause_ = false;
    queueAttemptsRemaining_ = offline_.transferQueue().size();
    advanceTransferQueue();
}

void LiveAccount::pauseTransferQueue()
{
    if (!queueRunning_) {
        if (queueWaitingForNetwork()) {
            append(setQueueReconnect(false)?tr("Transfer queue paused."):tr("Could not save the protected transfer queue."));
        }
        return;
    }
    queuePause_ = true;
    if(!setQueueReconnect(false))append(tr("Could not save the protected transfer queue."));
    else append(tr("Pausing after the active transfers…"));
}

bool LiveAccount::allowQueuedUploadRetry(int index)
{
    if(!canSync()||queueRunning_)return false;
    auto jobs=offline_.transferQueue();
    if(index<0||index>=jobs.size())return false;
    auto job=jobs.at(index).toObject();
    if(job.value("kind")!="upload"||!job.contains("checkStamp")||!job.value("checked").toBool())return false;
    if(!setQueueReconnect(false)){
        append(tr("Could not save the protected transfer queue."));
        return false;
    }
    job.remove("checkStamp");
    job.remove("checked");
    job.remove("lastError");
    jobs.replace(index,job);
    if(!saveTransferQueue(jobs))return false;
    emit changed();
    return true;
}

void LiveAccount::advanceTransferQueue()
{
    if (!queueRunning_) return;
    if (!active() || busy() || queuePause_) {
        endTransferQueue(false);
        append(tr("Transfer queue paused."));
        return;
    }
    const auto jobs = offline_.transferQueue();
    if (jobs.isEmpty()) {
        endTransferQueue(false);
        append(tr("Transfer queue complete."));
        postNotification(tr("Transfer queue complete"));
        refresh();
        return;
    }
    if (queueAttemptsRemaining_ <= 0) {
        endTransferQueue(false);
        append(tr("Queue run finished. Failed files remain in the queue."));
        return;
    }
    if (!transferNetworkReady()) {
        if(endTransferQueue(true))
            append(prefs_.wifiTransfers()?tr("The queue will continue when Wi-Fi reconnects."):
                                           tr("The queue will retry when the connection returns."));
        else append(tr("Could not save the protected transfer queue."));
        return;
    }
    if(prefs_.parallelTransfers()&&startTransferBatch(jobs))return;
    --queueAttemptsRemaining_;
    const auto job = jobs.first().toObject();
    const auto name = job.value("name").toString();
    const auto folder = job.value("folder").toString().toLatin1();
    bool validBytes = false;
    const auto bytes = job.value("bytes").toString().toULongLong(&validBytes);
    const bool upload = job.value("kind") == "upload";
    if (!safeName(name) || !mf::drive::id(folder.toStdString()) || !validBytes ||
        bytes > mf::download::maxSavedBytes ||
        (!upload && job.value("kind") != "download")) {
        endTransferQueue(false);
        append(tr("Remove the invalid item at the front of the transfer queue."));
        return;
    }
    QByteArray frame;
    const bool large=bytes>mf::download::maxBytes;
    transferSource_.clear();
    if (upload) {
        auto path = job.value("path").toString();
        if (!job.contains("path")) {
            const auto downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
            if (!downloads.isEmpty()) path = QDir(downloads).filePath(name);
        }
        if (path.isEmpty() || path.size() > 4096 || readableDeviceFile(path) != path || QFileInfo(path).fileName() != name) {
            endTransferQueue(false);
            append(tr("The queued source is unavailable. Remove this item and add the file again."));
            return;
        }
        if(job.contains("checkStamp")){
            const auto stamp=job.value("checkStamp").toString();
            if(stamp.isEmpty()||largeUploadStamp(path,bytes)!=stamp){
                endTransferQueue(false);
                append(tr("The queued file changed or could not be prepared. Remove it and add the current copy."));
                return;
            }
            frame="CHECK-QUEUED-PUT "+folder+' '+name.toUtf8().toHex()+' '+QByteArray::number(bytes)+' '+
                QFile::encodeName(path).toHex()+' '+stamp.toLatin1()+'\n';
            queuedTransfer_=true;
            transferName_=name;
            transferSource_=path;
            status_=tr("Queued upload could not be confirmed. Inspect its cloud destination before retrying.");
            send(frame,QueueUploadCheckReply,630000);
            return;
        }
        auto attemptStamp=largeUploadStamp(path,bytes);
        if(attemptStamp.isEmpty()){
            endTransferQueue(false);
            append(tr("The queued file changed or could not be prepared. Remove it and add the current copy."));
            return;
        }
        const bool resumable=bytes&&prefs_.resumeQueuedUploads();
        if(resumable){
            QString stamp;
            if(large){
                stamp=largeUploadStamp(path,bytes);
                if(stamp!=job.value("stamp").toString())stamp.clear();
            }else if(fileHash(path,&stamp)!=job.value("hash").toString().toLatin1())stamp.clear();
            if(!stamp.isEmpty())
                frame=prepareLargeUpload(path,QString::fromLatin1(folder),name,bytes,stamp,{},true);
            if(frame.isEmpty()||!loadUploadProgress(job)){
                savedUploadStage_.reset();
                clearProgress();
                endTransferQueue(false);
                append(tr("Could not prepare resumable upload. Check the original file and space in Downloads."));
                return;
            }
            attemptStamp=stamp;
        }else if(large){
            const auto stamp=job.value("stamp").toString();
            if(!stamp.isEmpty()&&stamp==largeUploadStamp(path,bytes))
                frame=prepareLargeUpload(path,QString::fromLatin1(folder),name,bytes,stamp);
            if(frame.isEmpty()){
                endTransferQueue(false);
                append(tr("The large queued upload changed or could not be prepared. Check the source and free space in Downloads."));
                return;
            }
        }else{
            const auto directory = QFileInfo(path).absolutePath();
            const auto workspace = QFile::encodeName(cache_->path()).toStdString();
            std::uint64_t staged = 0;
            if (!exactDirectory(directory,false) || !mf::upload::stage(QFile::encodeName(directory).toStdString(),
                    QFile::encodeName(name).toStdString(), workspace, staged)) {
                endTransferQueue(false);
                append(tr("Queued upload is unavailable. Check the source file and available memory."));
                return;
            }
            const auto source = QDir(cache_->path()).filePath(QString::fromLatin1(mf::upload::payload));
            const auto stagedHash = fileHash(source);
            if (staged != bytes || stagedHash.isEmpty() || largeUploadStamp(path,bytes)!=attemptStamp ||
                stagedHash != job.value("hash").toString().toLatin1() || !prepareProgress(bytes)) {
                endTransferQueue(false);
                if (!QFile::remove(source)) { stop(tr("Could not clear private upload staging.")); return; }
                append(tr("The queued file changed or could not be prepared. Remove it and add the current copy."));
                return;
            }
            frame="SYNC-PUT "+folder+" - "+name.toUtf8().toHex()+' '+QByteArray::number(bytes)+'\n';
        }
        queueAdmissionStamps_=QStringList{attemptStamp};
        frame.prepend("GUARDED-UPLOAD ");
        transferSource_=path;
    } else {
        const auto id = job.value("id").toString().toLatin1();
        if(!mf::drive::id(id.toStdString())){
            endTransferQueue(false);
            append(tr("The queued download is unavailable."));
            return;
        }
        const auto directory=queuedDownloadDirectory(job);
        if (!approvedDeviceDirectory(directory)) {
            endTransferQueue(false);
            append(tr("The queued download folder is unavailable."));
            return;
        }
        const bool resume=bytes&&prefs_.resumeQueuedDownloads();
        if(large||resume){
            const bool prepared=resume?prepareResumableDownload(directory,QString::fromLatin1(id),name,bytes):
                prepareLargeDownload(directory,bytes);
            if(!prepared){
                endTransferQueue(false);
                append(tr("Could not prepare the queued download in its destination folder."));
                return;
            }
            const auto stage=resume?resumedDownloadStage_:savedDownloadStage_->path();
            frame=resume?"QUEUED-RESUME-LARGE ":"QUEUED-SAVE-LARGE ";
            frame+=folder+' '+id+' '+QByteArray::number(bytes)+' '+name.toUtf8().toHex()+' '+
                QFile::encodeName(stage).toHex()+'\n';
        }else{
            if(!prepareProgress(bytes)){
                endTransferQueue(false);
                append(tr("Could not prepare the queued download."));
                return;
            }
            frame="QUEUED-GET "+folder+' '+id+' '+name.toUtf8().toHex()+' '+QByteArray::number(bytes)+'\n';
        }
    }
    queuedTransfer_ = true;
    transferName_ = name;
    status_ = upload ? tr("Uploading queued file…") : tr("Downloading queued file…");
    const bool disk=large||!uploadProgressId_.isEmpty();
    send(frame,upload?(disk?UploadReply:QueuedUploadReply):DownloadReply,disk?3630000:630000);
}

bool LiveAccount::startTransferBatch(const QJsonArray& jobs)
{
    const int limit=qMin(qMin(jobs.size(),queueAttemptsRemaining_),int(mf::transferBatch::limit));
    if(limit<2)return false;
    const auto kind=jobs.at(0).toObject().value("kind").toString();
    const bool upload=kind=="upload";
    if(!upload&&kind!="download")return false;
    const bool keepProgress=upload?prefs_.resumeQueuedUploads():prefs_.resumeQueuedDownloads();
    const bool resume=keepProgress&&jobs.at(0).toObject().value("bytes").toString().toULongLong()>0;
    const auto directory=upload?QStandardPaths::writableLocation(QStandardPaths::DownloadLocation):
        queuedDownloadDirectory(jobs.at(0).toObject());
    if(!approvedDeviceDirectory(directory))return false;
    QByteArray frame(resume?"BATCH-RESUME-":"BATCH-");
    frame+=upload?"PUT":"GET";
    quint64 total=0;
    QSet<QString> seenNames;
    std::vector<std::unique_ptr<QTemporaryDir>> stages;
    QStringList paths;
    QVector<QByteArray> uploadIds;
    QStringList admissionStamps;
    for(int i=0;i<limit;++i){
        const auto row=jobs.at(i).toObject();
        const auto name=row.value("name").toString();
        const auto folder=row.value("folder").toString().toLatin1(),id=row.value("id").toString().toLatin1();
        bool valid=false;
        const auto bytes=row.value("bytes").toString().toULongLong(&valid);
        const auto key=upload?QString::fromLatin1(folder)+QLatin1Char(':')+name:name;
        if(row.value("kind")!=kind||(!upload&&queuedDownloadDirectory(row)!=directory)||
           !valid||bytes>mf::download::maxSavedBytes-total||
           row.contains("checkStamp")||(keepProgress&&(bytes>0)!=resume)||
           !safeName(name)||seenNames.contains(key)||!mf::drive::id(folder.toStdString()))break;
        QByteArray stamp,source;
        if(upload){
            const auto path=row.contains("path")?row.value("path").toString():QDir(directory).filePath(name);
            if(readableDeviceFile(path)!=path||QFileInfo(path).fileName()!=name)break;
            QString checkedStamp;
            if(bytes>mf::download::maxBytes){
                checkedStamp=largeUploadStamp(path,bytes);
                if(checkedStamp!=row.value("stamp").toString())break;
            }else if(fileHash(path,&checkedStamp)!=row.value("hash").toString().toLatin1())break;
            if(checkedStamp.isEmpty())break;
            stamp=checkedStamp.toLatin1();
            source=QFile::encodeName(path).toHex();
        }else if(!mf::drive::id(id.toStdString()))break;
        std::unique_ptr<QTemporaryDir> stage;
        QString path;
        if(resume&&!upload)path=openDownloadCheckpoint(directory,QString::fromLatin1(id),name,bytes);
        else {
            stage.reset(new QTemporaryDir(QDir(directory).filePath(
                QString::fromLatin1(upload?mf::upload::stagePrefix:mf::download::savedPrefix)+QStringLiteral("XXXXXX"))));
            if(stage->isValid())path=stage->path();
        }
        if(path.isEmpty())break;
        total+=bytes;
        seenNames.insert(key);
        const auto staging=QFile::encodeName(path).toHex();
        if(upload)
            frame+=' '+folder+'|'+name.toUtf8().toHex()+'|'+QByteArray::number(bytes)+'|'+source+'|'+staging+'|'+stamp;
        else
            frame+=' '+folder+'|'+id+'|'+QByteArray::number(bytes)+'|'+name.toUtf8().toHex()+'|'+staging;
        stages.push_back(std::move(stage));
        paths.append(path);
        if(upload){
            admissionStamps.append(QString::fromLatin1(stamp));
            if(resume)uploadIds.append(uploadProgressId(row));
        }
    }
    std::vector<mf::transferBatch::Item> parsed;
    bool parsedUpload=false;
    if(!mf::transferBatch::decode(frame.toStdString(),parsed,parsedUpload)||parsedUpload!=upload||
       !prepareProgress(total))return false;
    for(int i=0;i<uploadIds.size();++i){
        if(!loadUploadCheckpoint(uploadIds.at(i),i)){
            clearProgress();
            return false;
        }
    }
    if(upload)frame.prepend("GUARDED-UPLOAD ");
    queueAttemptsRemaining_-=int(stages.size());
    queueBatchStages_=std::move(stages);
    queueBatchPaths_=std::move(paths);
    queueBatchUploadIds_=std::move(uploadIds);
    queueAdmissionStamps_=std::move(admissionStamps);
    queueBatchUpload_=upload;
    queuedTransfer_=true;
    const auto count=int(queueBatchStages_.size());
    transferName_=upload?tr("%n queued upload(s)",nullptr,count):tr("%n queued download(s)",nullptr,count);
    status_=upload?tr("Uploading queued files…"):tr("Downloading queued files…");
    frame+='\n';
    send(frame,TransferBatchReply,3630000);
    return true;
}

bool LiveAccount::handleUploadAdmission(bool exited)
{
    const QByteArray prefix("UPLOAD-READY ");
    if(prefix.startsWith(output_)&&output_!=prefix)return true;
    if(!output_.startsWith(prefix))return false;
    if(!output_.endsWith('\n')&&!exited&&output_.size()<prefix.size()+2)return true;
    const int slot=output_.size()==prefix.size()+2&&output_.endsWith('\n')?output_.at(prefix.size())-'0':-1;
    const bool folder=guardedFolderUpload_&&expected_==SyncWriteReply&&folderSync_;
    const bool queue=queuedTransfer_&&(expected_==UploadReply||expected_==QueuedUploadReply||
        (expected_==TransferBatchReply&&queueBatchUpload_));
    if(exited||slot<0||std::size_t(slot)>=mf::transferBatch::limit||
       !(folder?slot==0:queue&&slot<queueAdmissionStamps_.size()&&!queueAdmissionStamps_.at(slot).isEmpty())){
        stop(tr("Unexpected queued upload reply."));
        return true;
    }
    if(cancelRequested_||(folder&&syncPauseRequested_)){
        stop(tr("Transfer cancelled."));
        return true;
    }
    bool saved=false;
    if(folder){
        saved=admitFolderUpload();
        guardedFolderUpload_=false;
    }else{
        auto jobs=offline_.transferQueue();
        if(slot<jobs.size()){
            auto job=jobs.at(slot).toObject();
            if(job.value("kind")=="upload"&&!job.contains("checkStamp")){
                job.insert("checkStamp",queueAdmissionStamps_.at(slot));
                job.remove("checked");
                jobs.replace(slot,job);
                saved=offline_.setTransferQueue(accountIdentity_,jobs);
            }
        }
        queueAdmissionStamps_[slot].clear();
    }
    wipe(output_);
    if(!saved||!offline_.syncCatalog()){
        stop(tr("Could not save the protected transfer queue."));
        return true;
    }
    const auto authorization="UPLOAD-START "+QByteArray::number(slot)+'\n';
    if(!process_||process_->write(authorization)!=authorization.size())stop(tr("Pipe write failed."));
    return true;
}

bool LiveAccount::handleTransferBatchReply(bool exited)
{
    if(expected_!=TransferBatchReply)return false;
    const QByteArray header("BATCH|"),failed("BATCH-FAILED\n");
    if(exited||output_==failed||output_.size()>failed.size()||
       (!header.startsWith(output_)&&!output_.startsWith(header)&&!failed.startsWith(output_))){
        stop(tr("Queued transfers could not be confirmed."));
        return true;
    }
    if(!output_.endsWith('\n'))return true;
    const auto results=output_.mid(header.size(),output_.size()-header.size()-1);
    auto jobs=offline_.transferQueue();
    if(std::size_t(results.size())!=queueBatchStages_.size()||jobs.size()<results.size()||
       std::any_of(results.begin(),results.end(),[this](char value){
           return value!='0'&&value!='1'&&(!queueBatchUpload_||value!='2');
       })){
        stop(tr("Invalid queued transfer results."));
        return true;
    }
    deadline_.stop();
    expected_=None;
    wipe(output_);
    keepUploadProgress();
    clearProgress();
    const bool wait=!queuePause_&&!cancelRequested_&&!transferNetworkReady();
    const bool skip=prefs_.skipFailedTransfers()&&!queuePause_&&!wait;
    bool failedAny=false;
    const bool upload=queueBatchUpload_;
    int first=0;
    for(int i=0;i<results.size();++i){
        auto job=jobs.at(first).toObject();
        const auto name=job.value("name").toString();
        const auto bytes=job.value("bytes").toString().toULongLong();
        auto saved=mf::download::Save::Error;
        if(results.at(i)=='1')saved=upload?mf::download::Save::Complete:
            publishLargeDownload(queueBatchPaths_.at(i),queuedDownloadDirectory(job),name,bytes);
        const bool ok=saved==mf::download::Save::Complete;
        const auto result=ok?(upload?tr("Cloud file confirmed"):tr("Saved in the destination folder")):
            results.at(i)=='2'?tr("Queued upload could not be confirmed. Inspect its cloud destination before retrying."):
            saved==mf::download::Save::Exists?tr("A file with that name already exists in the destination folder."):
            tr("The transfer stopped or could not be saved.");
        if(ok)jobs.removeAt(first);
        else{
            failedAny=true;
            if(results.at(i)=='0')job.remove("checkStamp");
            job.insert(QStringLiteral("lastError"),result);
            if(skip){jobs.removeAt(first);jobs.append(job);}
            else jobs.replace(first++,job);
        }
        transferName_=name;
        transferSource_=upload?job.value("path").toString():QDir(queuedDownloadDirectory(job)).filePath(name);
        if(!recordTransfer(!upload,ok,result,&jobs)){
            stop(tr("The transfer queue could not be saved. Check the destination before retrying."));
            return true;
        }
        if(ok&&upload)offline_.removeUploadCheckpoint(uploadProgressId(job));
        if(ok&&!upload&&!queueBatchStages_[std::size_t(i)]){
            const auto stage=queueBatchPaths_.at(i);
            QFile::remove(QDir(stage).filePath(QString::fromLatin1(mf::download::payload)));
            QDir().rmdir(stage);
        }
    }
    queueBatchStages_.clear();
    queueBatchPaths_.clear();
    queueBatchUploadIds_.clear();
    queueAdmissionStamps_.clear();
    queueBatchUpload_=false;
    queuedTransfer_=cancelRequested_=false;
    if(failedAny&&wait){
        append(endTransferQueue(true)?tr("The queue will retry when the connection returns."):
            tr("Could not save the protected transfer queue."));
    }else if(failedAny&&!skip){
        endTransferQueue(false);
        append(tr("Some transfers could not be saved. They remain in the queue."));
    }else advanceTransferQueue();
    return true;
}

bool LiveAccount::handleQueueUploadCheck(bool exited)
{
    if(expected_!=QueueUploadCheckReply)return false;
    const QByteArray match("UPLOAD-MATCH\n"), unconfirmed("UPLOAD-UNCONFIRMED\n");
    if(exited||(!match.startsWith(output_)&&!unconfirmed.startsWith(output_))){
        stop(tr("Unexpected queued upload reply."));
        return true;
    }
    if(output_!=match&&output_!=unconfirmed)return true;
    deadline_.stop();
    expected_=None;
    const bool confirmed=output_==match;
    wipe(output_);
    queuedTransfer_=false;
    auto jobs=offline_.transferQueue();
    if(jobs.isEmpty()){
        stop(tr("Protected transfer queue unavailable."));
        return true;
    }
    auto job=jobs.first().toObject();
    const auto message=confirmed?tr("Cloud file confirmed"):
        tr("Queued upload could not be confirmed. Inspect its cloud destination before retrying.");
    if(confirmed)jobs.removeAt(0);
    else {
        job.insert("lastError",message);
        job.insert("checked",true);
        jobs.replace(0,job);
    }
    const bool saved=recordTransfer(false,confirmed,message,&jobs);
    if(saved){
        if(confirmed){
            offline_.removeUploadCheckpoint(uploadProgressId(job));
            advanceTransferQueue();
            return true;
        }
    }
    const bool waiting=saved&&!queuePause_&&!transferNetworkReady();
    const bool stopped=endTransferQueue(waiting);
    append(saved&&stopped?message:tr("Could not save the protected transfer queue."));
    return true;
}

bool LiveAccount::handleQueuedUploadReply(bool exited)
{
    if (expected_ != QueuedUploadReply) return false;
    const QByteArray success("SYNC-OK "), refused("SYNC-REFUSED\n"), failed("SYNC-FAILED\n");
    if (exited || output_.size() > 25 || (!success.startsWith(output_) && !output_.startsWith(success) &&
        !refused.startsWith(output_) && !failed.startsWith(output_))) {
        stop(tr("Unexpected queued upload reply."));
        return true;
    }
    if (!output_.endsWith('\n')) return true;
    const bool complete = output_.startsWith(success) &&
        mf::drive::id(output_.mid(success.size(), output_.size() - success.size() - 1).toStdString());
    if (!complete && output_ != refused) {
        stop(tr("Queued upload could not be confirmed. Inspect its cloud destination before retrying."));
        return true;
    }
    deadline_.stop();
    expected_ = None;
    wipe(output_);
    const bool cancelled = cancelRequested_;
    cancelRequested_ = false;
    finishQueuedTransfer(complete, cancelled ? tr("Transfer cancelled.") :
        tr("Upload refused. Check the cloud destination for a name collision."));
    return true;
}

void LiveAccount::finishQueuedTransfer(bool success, const QString& failure)
{
    clearProgress();
    queueAdmissionStamps_.clear();
    auto jobs = offline_.transferQueue();
    if (jobs.isEmpty() || !cache_) {
        stop(tr("Protected transfer queue unavailable."));
        return;
    }
    const auto job = jobs.first().toObject();
    const bool download = job.value("kind") == "download";
    const bool waitForNetwork=!success&&!queuePause_&&!cancelRequested_&&!transferNetworkReady();
    if(!download){
        if(success&&uploadProgressId_.isEmpty())offline_.removeUploadCheckpoint(uploadProgressId(job));
        finishUploadProgress(success);
    }
    const auto payload = QDir(cache_->path()).filePath(QString::fromLatin1(
        download ? mf::download::payload : mf::upload::payload));
    QString result = failure;
    if (success && download) {
        const auto directory = queuedDownloadDirectory(job);
        const auto bytes=job.value("bytes").toString().toULongLong();
        const auto saved=!resumedDownloadStage_.isEmpty()?
            publishLargeDownload(resumedDownloadStage_,directory,transferName_,bytes):
            savedDownloadStage_?
            publishLargeDownload(savedDownloadStage_->path(),directory,transferName_,bytes):
            !approvedDeviceDirectory(directory)?mf::download::Save::Error:publishDownload(payload,directory,transferName_,bytes,false);
        success = saved == mf::download::Save::Complete;
        if (success) transferSource_=QDir(directory).filePath(transferName_);
        result = saved == mf::download::Save::Exists ? tr("A file with that name already exists in the destination folder.") :
            tr("Could not save the file in the destination folder.");
    }
    if(success&&!resumedDownloadStage_.isEmpty()){
        QFile::remove(QDir(resumedDownloadStage_).filePath(QString::fromLatin1(mf::download::payload)));
        QDir().rmdir(resumedDownloadStage_);
    }
    resumedDownloadStage_.clear();
    const bool cleared=download?(savedDownloadStage_?savedDownloadStage_->remove():
        (!QFileInfo::exists(payload)||QFile::remove(payload))):clearUploadSnapshot();
    savedDownloadStage_.reset();
    if(!cleared){
        stop(tr("Could not clear private transfer staging."));
        return;
    }
    queuedTransfer_ = false;
    if (!success) {
        auto item=job;
        if(!download&&!queuePause_)item.remove("checkStamp");
        item.insert(QStringLiteral("lastError"),result);
        const bool skip=prefs_.skipFailedTransfers()&&!queuePause_&&!waitForNetwork&&queueAttemptsRemaining_>0&&jobs.size()>1;
        if(skip){jobs.removeAt(0);jobs.append(item);}
        else jobs.replace(0,item);
        const bool saved=recordTransfer(download,false,result,&jobs);
        if(skip&&saved){advanceTransferQueue();return;}
        if (endTransferQueue(saved&&waitForNetwork)&&saved&&waitForNetwork) {
            append(tr("The queue will retry when the connection returns."));
        } else append(result);
        return;
    }
    jobs.removeAt(0);
    if (!recordTransfer(download,true,download ? tr("Saved in the destination folder") : tr("Cloud file confirmed"),&jobs)) {
        endTransferQueue(false);
        append(tr("The file transferred but the queue could not be saved. Check the destination before retrying."));
        return;
    }
    advanceTransferQueue();
}

void LiveAccount::postNotification(const QString& message)
{
    const auto service = QStringLiteral("org.freedesktop.Notifications");
    auto call = QDBusMessage::createMethodCall(service, QStringLiteral("/org/freedesktop/Notifications"),
                                               service, QStringLiteral("Notify"));
    call.setArguments(QVariantList{QStringLiteral("Newuser Storage M"), uint(0), QStringLiteral("harbour-storagem"),
        message, QString(), QVariant::fromValue(QStringList()), QVariantMap{{"desktop-entry", "harbour-drivefishm"}}, -1});
    QDBusConnection::sessionBus().asyncCall(call, 2000);
}
