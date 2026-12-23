// Encrypted download-only snapshots through the authenticated worker.
void LiveAccount::pinCurrentFolder(){
    if(!canSync()||id_.isEmpty()||!viewMode_.isEmpty())return;
    OfflineVault::Copy next;
    next.id=id_;
    next.name=title_;
    next.folder=true;
    startOffline(next);
}

void LiveAccount::pinOffline(const QString& id){
    if(!canSync()||!viewMode_.isEmpty())return;
    for(const auto& value:browserEntries_){
        const auto row=value.toMap();
        if(row.value(QStringLiteral("id")).toString()!=id)continue;
        OfflineVault::Copy next;
        next.id=id;
        next.parent=id_;
        next.name=row.value(QStringLiteral("name")).toString();
        next.folder=row.value(QStringLiteral("directory")).toBool();
        startOffline(next);
        return;
    }
}

void LiveAccount::pinOfflineSelection(const QStringList& ids)
{
    if (!canSync()||!canMutate()||!offlineSelection_.isEmpty()||ids.isEmpty()) return;
    const auto rows=selectedBrowserEntries(ids);
    QQueue<OfflineVault::Copy> selection;
    for (const auto& value:rows) {
        const auto row=value.toMap();
        const auto id=row.value("id").toString();
        const bool folder=row.value("directory").toBool();
        const auto name=row.value("name").toString();
        if (!mf::drive::id(id.toStdString())||!safeName(name)||
            (!folder&&(!row.value("canDownload").toBool()||row.value("bytes").toULongLong()>OfflineVault::maxFileBytes)))
            continue;
        OfflineVault::Copy copy;
        copy.id=id;
        copy.parent=id_;
        copy.name=name;
        copy.folder=folder;
        selection.enqueue(copy);
    }
    if (selection.isEmpty()) {
        append(tr("No selected items can be saved offline."));
        return;
    }
    offlineSelection_.swap(selection);
    startOffline(offlineSelection_.dequeue());
    if (!offlineJob_) offlineSelection_.clear();
}

void LiveAccount::syncOffline(const QString& id){
    if(!canStartSync())return;
    auto copy=offline_.copy(id);
    if(copy.id.isEmpty()||copy.localEdit)return;
    copy.files.clear();
    startOffline(copy);
}

void LiveAccount::syncDueOffline(){
    if(!canStartSync()||id_.isEmpty())return;
    const auto now=QDateTime::currentMSecsSinceEpoch();
    const qint64 interval=15*60*1000;
    // Copies are ordered most-recent first. Give older selections priority.
    const auto copies=offline_.copies();
    for(int index=copies.size()-1;index>=0;--index){
        const auto row=copies.at(index).toMap();
        if (row.value("localEdit").toBool()) continue;
        const auto id=row.value(QStringLiteral("id")).toString();
        const auto last=qMax(row.value(QStringLiteral("updated")).toDateTime().toMSecsSinceEpoch(),offlineAttempts_.value(id));
        if(now-last<interval)continue;
        syncOffline(id);
        return;
    }
}

QVariantList LiveAccount::offlineCopies() const
{
    if (!offlineReady()) return {};
    auto rows = offline_.copies();
    for (auto& entry : rows) {
        auto copy = entry.toMap();
        if (!copy.value("folder").toBool()) {
            const auto name = copy.value("name").toString();
            const auto bytes = copy.value("bytes").toULongLong();
            copy.insert(QStringLiteral("previewable"), canPreviewLocalFile(name, bytes));
            copy.insert(QStringLiteral("internalPreviewable"), canPreviewLocalFile(name, bytes, false));
        }
        entry = copy;
    }
    return rows;
}

QVariantList LiveAccount::offlineFiles(const QString& id) const
{
    if (!offlineReady()) return {};
    auto files = offline_.files(id);
    for (auto& entry : files) {
        auto file = entry.toMap();
        const auto name = file.value("name").toString();
        const auto bytes = file.value("bytes").toULongLong();
        file.insert(QStringLiteral("previewable"), canPreviewLocalFile(name, bytes));
        file.insert(QStringLiteral("internalPreviewable"), canPreviewLocalFile(name, bytes, false));
        entry = file;
    }
    return files;
}
QString LiveAccount::offlineUsage() const
{
    if(!offlineReady())return {};
    const auto available = offline_.availableBytes(QString());
    return tr("%1 used · %2 available").arg(storageSize(offline_.byteLimit() - available),
                                            storageSize(qMin(available, offline_.writableBytes())));
}
qreal LiveAccount::offlineUsageRatio() const
{
    if (!offlineReady()) return 0;
    const auto capacity = offline_.byteLimit();
    return capacity ? qreal(capacity - offline_.availableBytes(QString())) / qreal(capacity) : 0;
}
int LiveAccount::offlineLimitMiB() const
{
    return offlineReady()?int(qMin<quint64>(offline_.byteLimit()/(1024*1024),
        std::numeric_limits<int>::max())):512;
}

QVariantMap LiveAccount::offlineStorage(const QString& chosen) const
{
    if (!offlineReady()) return {};
    constexpr quint64 MiB = 1024 * 1024;
    const auto used = offline_.byteLimit() - offline_.availableBytes(QString());
    const auto minimum = qMax(OfflineVault::quota / MiB, (used + MiB - 1) / MiB);
    const auto cap = quint64(std::numeric_limits<int>::max());
    QVariantList drives;
    auto addDrive = [&](const QString& volume, const QString& name) {
        const bool current = volume == offline_.storageFolder();
        const auto capacity = offline_.moveCapacity(volume);
        const auto maximum = qMax(minimum, ((current ? used : 0) + capacity) / MiB);
        drives.append(QVariantMap{{"id", volume}, {"name", name}, {"current", current},
            {"free", storageSize(OfflineVault::volumeFreeBytes(volume))},
            {"maximum", int(qMin(maximum, cap))}, {"canMove", current || capacity > used}});
    };
    addDrive(QString(), tr("Phone"));
    const auto volumes = OfflineVault::removableVolumes();
    for (const auto& volume : volumes) {
        const auto name = QStorageInfo(volume).displayName();
        addDrive(volume, name.isEmpty() ? QFileInfo(volume).fileName() : name);
    }
    const auto current = offline_.storageFolder();
    if (!current.isEmpty() && !volumes.contains(current)) addDrive(current, current);
    if (!chosen.isEmpty() && chosen != current && !volumes.contains(chosen) && approvedDeviceDirectory(chosen))
        addDrive(chosen, chosen);
    return {{"minimum", int(qMin(minimum, cap))}, {"selected", offlineLimitMiB()},
        {"used", storageSize(used)}, {"drives", drives}};
}

void LiveAccount::changeOfflineStorage(const QString& volume, int limit)
{
    if (!offlineReady() || busy() || !remembered_.ownsJournal()) return;
    if (volume == offline_.storageFolder()) {
        setOfflineLimitMiB(limit);
        return;
    }
    const auto storage = offlineStorage(volume);
    bool eligible = false;
    for (const auto& row : storage.value("drives").toList()) {
        const auto drive = row.toMap();
        if (drive.value("id").toString() == volume && drive.value("canMove").toBool())
            eligible = limit >= storage.value("minimum").toInt() && limit <= drive.value("maximum").toInt();
    }
    if (!eligible || !offline_.startMove(volume)) {
        append(tr("Could not move the offline vault."));
        return;
    }
    clearPreviews();
    offlineMoveLimit_ = limit;
    offlineMoveTimer_.start(150);
    append(tr("Moving encrypted offline storage…"));
}

void LiveAccount::setOfflineLimitMiB(int limit)
{
    if (!offlineReady() || busy()) return;
    const auto storage = offlineStorage();
    int maximum = 0;
    for (const auto& row : storage.value("drives").toList()) {
        const auto drive = row.toMap();
        if (drive.value("current").toBool()) maximum = drive.value("maximum").toInt();
    }
    if (limit < storage.value("minimum").toInt() || limit > maximum) {
        append(tr("Could not change the limit. Make sure it is above the space currently used."));
        return;
    }
    const auto account=accountIdentity_.isEmpty()?offline_.account():accountIdentity_;
    if(offline_.setByteLimit(account,quint64(limit)*1024*1024))append(tr("Offline storage limit updated."));
    else append(tr("Could not change the limit. Make sure it is above the space currently used."));
}

void LiveAccount::removeOffline(const QString& id){
    if(!offlineReady()||syncing())return;
    if(offline_.remove(id)){offlineAttempts_.remove(id);append(tr("Offline copy removed."));}
    else append(tr("Could not remove the offline copy."));
}

void LiveAccount::exportOffline(const QString& id,const QString& file){
    exportOfflineFile(id,file,false);
}
void LiveAccount::shareOffline(const QString& id,const QString& file){
    exportOfflineFile(id,file,true);
}
void LiveAccount::exportOfflineFile(const QString& id,const QString& file,bool share){
    if(!offlineReady()||syncing())return;
    const auto directory=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if(!approvedDeviceDirectory(directory)){append(tr("Downloads is unavailable."));return;}
    const auto copy=offline_.copy(id);
    const auto entry=std::find_if(copy.files.begin(),copy.files.end(),[&](const OfflineVault::File& item){
        return QString::fromLatin1(item.object)==file;
    });
    if(entry==copy.files.end())return;
    const bool large=entry->bytes>mf::download::maxBytes;
    std::unique_ptr<QTemporaryDir> stage=large?
        std::unique_ptr<QTemporaryDir>(new QTemporaryDir(QDir(directory).filePath(QStringLiteral(".megafish-save-XXXXXX")))):
        privateRamDirectory();
    if(!stage||!stage->isValid()){append(tr("Could not prepare export storage."));return;}
    QString name;
    quint64 bytes=0;
    const auto staging=QDir(stage->path()).filePath(QString::fromLatin1(mf::download::payload));
    if(!offline_.decrypt(id,file,staging,name,bytes)){
        append(tr("Could not authenticate and open the offline copy."));
        return;
    }
    const auto saved=large?publishLargeDownload(stage->path(),directory,name,bytes):
        publishDownload(staging,directory,name,bytes,true);
    if(saved==mf::download::Save::Complete){
        append(tr("Offline copy exported to Downloads."));
        if(share)emit shareLocalFile(QDir(directory).filePath(name));
        else {
            emit offlineExported(file, name);
            if(!openDownload(name))append(tr("Exported to Downloads. Open the file from File Browser."));
        }
    }else if(saved==mf::download::Save::Exists)append(tr("A file with that name already exists in Downloads."));
    else append(tr("Could not export to Downloads."));
}

void LiveAccount::exportOfflineFolder(const QString& id)
{
    if (!offlineReady() || syncing()) return;
    const auto copy = offline_.copy(id);
    const auto downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!copy.folder || !safeName(copy.name) || downloads.isEmpty() ||
        QFileInfo(downloads).canonicalFilePath() != downloads) return;
    const auto destination = QDir(downloads).filePath(copy.name);
    const QFileInfo current(destination);
    if (current.exists() || current.isSymLink()) {
        append(tr("That folder already exists in Downloads."));
        return;
    }
    QTemporaryDir pending(QDir(downloads).filePath(QStringLiteral(".drivefish-export-XXXXXX")));
    if (!pending.isValid()) {
        append(tr("Could not prepare a folder in Downloads."));
        return;
    }
    for (const auto& entry : copy.files) {
        QString parent = pending.path();
        for (int i = 0; i + 1 < entry.path.size(); ++i)
            parent = QDir(parent).filePath(entry.path.at(i));
        if (entry.path.isEmpty() || !QDir().mkpath(parent) || QFileInfo(parent).canonicalFilePath() != parent) {
            append(tr("Could not create the exported folder structure."));
            return;
        }
        const auto path = QDir(parent).filePath(entry.path.last());
        QString name;
        quint64 bytes = 0;
        if (QFileInfo::exists(path) || QFileInfo(path).isSymLink() ||
            !offline_.decrypt(id,QString::fromLatin1(entry.object),path,name,bytes)) {
            append(tr("Could not decrypt the folder or save it in Downloads."));
            return;
        }
    }
    const auto from = QFile::encodeName(pending.path());
    const auto to = QFile::encodeName(destination);
    // Linux publishes the complete directory without replacing an existing name.
    if (syscall(SYS_renameat2, AT_FDCWD, from.constData(), AT_FDCWD, to.constData(), RENAME_NOREPLACE)) {
        append(tr("Could not publish the exported folder. Check Downloads."));
        return;
    }
    pending.setAutoRemove(false);
    append(tr("Folder exported to Downloads."));
}

void LiveAccount::publishOfflineEdit(const QString& copyId,const QString& objectId,const QString& filename)
{
    if (!canSync() || !cache_ || queueRunning_ || sharedUpload_ || !safeName(filename)) return;
    if (prefs_.wifiTransfers()&&!wifiAvailable()) {
        append(tr("Connect to Wi-Fi to upload this edit."));
        return;
    }
    const auto copy=offline_.copy(copyId);
    if (copy.id.isEmpty() || copy.localEdit) return;
    const auto file=std::find_if(copy.files.cbegin(),copy.files.cend(),[&](const OfflineVault::File& entry){
        return QString::fromLatin1(entry.object)==objectId;
    });
    if (file==copy.files.cend() || file->path.isEmpty() || !safeName(file->path.last()) ||
        !mf::drive::id(file->id.toStdString())) return;
    const auto downloads=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const auto path=QDir(downloads).filePath(filename);
    const QFileInfo source(path);
    if (!approvedDeviceDirectory(downloads) || readableDeviceFile(path)!=path || source.size()<0) {
        append(tr("Choose a readable edited file in Downloads."));
        return;
    }
    const auto size=quint64(source.size());
    const auto originalName=file->path.last();
    QByteArray frame;
    if (size>mf::download::maxBytes) {
        const auto stamp=largeUploadStamp(path,size);
        if (!stamp.isEmpty()) frame=prepareLargeUpload(path,file->id,originalName,size,stamp,file->id);
        if (!frame.isEmpty()) frame.replace(0,4,"EDIT");
    } else {
        std::uint64_t staged=0;
        if (mf::upload::stage(QFile::encodeName(downloads).toStdString(),
                             QFile::encodeName(filename).toStdString(),QFile::encodeName(cache_->path()).toStdString(),staged)) {
            if (prepareProgress(staged)) {
                frame="EDIT-PUT "+file->id.toLatin1()+' '+file->id.toLatin1()+' '+originalName.toUtf8().toHex()+
                    ' '+QByteArray::number(qulonglong(staged))+'\n';
            } else if (!clearUploadSnapshot()) {
                stop(tr("Could not clear private edit staging."));
                return;
            }
        }
    }
    if (frame.isEmpty()) {
        append(tr("Could not prepare the edited file."));
        return;
    }
    transferName_=originalName;
    transferSource_=path;
    status_=tr("Uploading the edited version…");
    send(frame,UploadReply,size>mf::download::maxBytes?3630000:630000);
}

void LiveAccount::saveLocalEdit(const QString& filename)
{
    if (!offlineReady() || syncing() || !safeName(filename)) return;
    const auto account = offline_.account();
    if (!offline_.accepts(account) || offline_.copies().size() >= OfflineVault::maxCopies) {
        append(tr("Unlock your account or remove an offline copy to make room."));
        return;
    }
    const auto directory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const auto ram = privateRamDirectory();
    std::uint64_t bytes = 0;
    if (directory.isEmpty() || !ram || !mf::upload::stage(QFile::encodeName(directory).toStdString(),
        QFile::encodeName(filename).toStdString(), QFile::encodeName(ram->path()).toStdString(), bytes)) {
        append(tr("Could not read the edited file in Downloads."));
        return;
    }
    if (bytes > offline_.availableBytes(QString())) {
        append(tr("There is insufficient room in the encrypted vault."));
        return;
    }
    const auto suffix = QUuid::createUuid().toRfc4122().toHex().left(12);
    OfflineVault::Copy edit;
    edit.id = QStringLiteral("ed17") + QString::fromLatin1(suffix);
    edit.name = filename;
    edit.localEdit = true;
    edit.updated = QDateTime::currentMSecsSinceEpoch();
    OfflineVault::File file;
    file.id = edit.id;
    file.path.append(filename);
    file.bytes = quint64(bytes);
    const auto staged = QDir(ram->path()).filePath(QString::fromLatin1(mf::upload::payload));
    if (!offline_.copy(edit.id).id.isEmpty() || !offline_.store(file, staged)) {
        append(tr("Could not encrypt the edited file."));
        return;
    }
    edit.files.append(file);
    if (!offline_.commit(account, edit)) {
        offline_.discard(edit.files);
        append(tr("Could not save the encrypted edit."));
        return;
    }
    append(tr("Edited copy saved in Offline files. You can remove the readable copy from Downloads."));
}

void LiveAccount::startOffline(OfflineVault::Copy copy){
    if(!canStartSync()||!safeName(copy.name)||(!copy.folder&&!mf::drive::id(copy.parent.toStdString())))return;
    if(offline_.copy(copy.id).id.isEmpty()&&offline_.copies().size()>=OfflineVault::maxCopies){
        append(tr("Remove an offline copy before adding another."));
        return;
    }
    const auto first=copy.folder?copy.id:copy.parent;
    std::unique_ptr<OfflineJob> job(new OfflineJob);
    job->copy=copy;
    job->returnFolder=id_;
    job->returnView=viewMode_;
    job->returnTerm=viewTerm_;
    job->returnOffset=offset_;
    job->remaining=offline_.availableBytes(copy.id);
    job->pending.enqueue(OfflineJob::Folder{first,QStringList()});
    job->seenFolders.insert(first);
    offlineAttempts_.insert(copy.id,QDateTime::currentMSecsSinceEpoch());
    syncPauseRequested_=false;
    offlineJob_=std::move(job);
    append(tr("Updating the encrypted offline copy…"));
    offlineNext();
}

void LiveAccount::offlineNext(){
    if(!offlineJob_)return;
    if(syncPauseRequested_){
        endOffline(tr("Sync stopped. The previous offline copy is kept."));
        return;
    }
    if(!syncAllowed()||!offline_.ready()){
        endOffline(tr("Sync paused. Reopen DriveFish M to retry."),false,false);
        return;
    }
    auto& job=*offlineJob_;
    if(!job.entries.isEmpty()){
        const auto row=job.entries.first();
        const auto bytes=row.value(QStringLiteral("bytes")).toULongLong();
        if(bytes>mf::download::maxBytes){
            job.writer=offline_.beginStore(bytes);
            if(!job.writer){endOffline(tr("Could not prepare the encrypted file."));return;}
            job.streamOffset=0;
            QByteArray command="VAULT-OPEN "+row.value(QStringLiteral("id")).toString().toLatin1()+' '+
                QByteArray::number(bytes)+'\n';
            send(command,VaultOpenReply,30000);
            return;
        }
        if(!downloadItem(job.entries.first(),false)&&syncing())
            endOffline(tr("A file is unavailable or could not be staged."));
        return;
    }

    if(!job.singleFound&&job.total>=0&&hasNext()){
        job.offset=offset_+entries_.size();
    }else if(!job.singleFound&&!job.pending.isEmpty()){
        job.current=job.pending.dequeue();
        job.offset=0;
        job.total=-1;
    }else{
        if(!job.copy.folder&&!job.singleFound){
            endOffline(tr("The cloud file could not be found. The previous offline copy is kept."));
            return;
        }
        job.copy.updated=QDateTime::currentMSecsSinceEpoch();
        if(offline_.commit(accountIdentity_,job.copy))endOffline(tr("Offline copy up to date."),true);
        else endOffline(tr("Could not save the encrypted offline copy."));
        return;
    }
    requestFolder(job.current.id,job.offset);
}

void LiveAccount::offlinePage(){
    auto& job=*offlineJob_;
    if(id_!=job.current.id||(job.total>=0&&job.total!=total_)){
        endOffline(tr("The cloud folder changed during sync. Try again."));
        return;
    }
    job.total=total_;
    if(total_>OfflineVault::maxEntries){
        endOffline(tr("This folder exceeds the %1-item offline copy limit.").arg(OfflineVault::maxEntries));
        return;
    }
    if(job.copy.folder&&job.current.id==job.copy.id)job.copy.name=title_;
    for(const auto& value:entries_){
        const auto row=value.toMap();
        const auto id=row.value(QStringLiteral("id")).toString();
        const auto name=row.value(QStringLiteral("name")).toString();
        const bool directory=row.value(QStringLiteral("directory")).toBool();
        if(!job.copy.folder&&(directory||job.copy.id!=id))continue;
        if(!safeName(name)||job.current.path.size()>=16){
            endOffline(tr("The copy contains an unsupported name or folder depth."));
            return;
        }
        if(directory){
            if(job.seenFolders.contains(id)||job.seenFolders.size()>=OfflineVault::maxEntries){
                endOffline(tr("Too many folders or the cloud tree changed during sync."));
                return;
            }
            auto path=job.current.path;
            path.append(name);
            job.pending.enqueue(OfflineJob::Folder{id,path});
            job.seenFolders.insert(id);
        }else{
            const auto bytes=row.value(QStringLiteral("bytes")).toULongLong();
            if(job.seenFiles.contains(id)||job.seenFiles.size()>=OfflineVault::maxEntries||
               bytes>job.remaining||bytes>OfflineVault::maxFileBytes||!row.value(QStringLiteral("canDownload")).toBool()){
                endOffline(tr("The selection exceeds the offline limit or contains an unavailable file."));
                return;
            }
            job.seenFiles.insert(id);
            job.remaining-=bytes;
            job.entries.append(row);
            if(!job.copy.folder){
                job.copy.name=name;
                job.singleFound=true;
                break;
            }
        }
    }
    offlineNext();
}

void LiveAccount::offlineDownload(bool complete){
    auto& job=*offlineJob_;
    if(!complete||!cache_||job.entries.isEmpty()){
        endOffline(tr("A file changed or could not be downloaded."));
        return;
    }
    const auto row=job.entries.takeFirst();
    OfflineVault::File object;
    object.id=row.value(QStringLiteral("id")).toString();
    object.path=job.current.path;
    object.path.append(downloadName_);
    object.bytes=downloadBytes_;
    const auto source=QDir(cache_->path()).filePath(QString::fromLatin1(mf::download::payload));
    const bool stored=offline_.store(object,source);
    if(stored)job.copy.files.append(object);
    if(!QFile::remove(source)){stop(tr("Could not clear private download staging."));return;}
    downloadName_.clear();
    transferName_.clear();
    downloadBytes_=0;
    if(!stored){endOffline(tr("Could not encrypt the offline file."));return;}
    offlineNext();
}

void LiveAccount::readVaultChunk()
{
    auto& job=*offlineJob_;
    const auto row=job.entries.first();
    const auto bytes=row.value(QStringLiteral("bytes")).toULongLong();
    const auto length=mf::media::vaultRange(job.streamOffset,bytes);
    if(!length){
        OfflineVault::File object;
        object.id=row.value(QStringLiteral("id")).toString();
        object.path=job.current.path;
        object.path.append(row.value(QStringLiteral("name")).toString());
        object.bytes=bytes;
        if(!job.writer->finish(object)){endOffline(tr("Could not finish encrypting the offline file."));return;}
        job.copy.files.append(object);
        job.entries.removeFirst();
        job.writer.reset();
        offlineNext();
        return;
    }
    status_=tr("Saving encrypted copy · %1 of %2").arg(storageSize(job.streamOffset),storageSize(bytes));
    QByteArray command="VAULT-READ "+QByteArray::number(job.streamOffset)+' '+
        QByteArray::number(qulonglong(length))+'\n';
    send(command,VaultReadReply,45000);
}

bool LiveAccount::handleVaultReply(bool exited)
{
    if(expected_!=VaultOpenReply&&expected_!=VaultReadReply)return false;
    const QByteArray complete("VAULT-OK\n"),refused("VAULT-REFUSED\n"),failed("VAULT-FAILED\n");
    if(exited||!offlineJob_||!offlineJob_->writer||!cache_||output_==failed||
       (!complete.startsWith(output_)&&!refused.startsWith(output_)&&!failed.startsWith(output_))){
        stop(tr("The protected download could not be confirmed."));
        return true;
    }
    if(!output_.endsWith('\n'))return true;
    const bool chunk=expected_==VaultReadReply,success=output_==complete;
    deadline_.stop();
    expected_=None;
    wipe(output_);
    if(!success){endOffline(tr("MEGA could not authenticate or download the offline file."));return true;}
    auto& job=*offlineJob_;
    if(chunk){
        const auto bytes=job.entries.first().value(QStringLiteral("bytes")).toULongLong();
        const auto length=mf::media::vaultRange(job.streamOffset,bytes);
        const auto path=QDir(cache_->path()).filePath(QString::fromLatin1(mf::media::vaultPayload));
        QFile input(path);
        bool ok=input.open(QIODevice::ReadOnly)&&input.size()==qint64(length);
        while(ok&&!input.atEnd()){
            auto data=input.read(256*1024);
            ok=!data.isEmpty()&&job.writer->append(data);
            wipe(data);
        }
        input.close();
        if(!QFile::remove(path)){stop(tr("Could not clear private download staging."));return true;}
        if(!ok){endOffline(tr("Could not encrypt the offline file."));return true;}
        job.streamOffset+=length;
    }
    if(syncPauseRequested_||!syncAllowed())endOffline(tr("Offline update stopped. The previous copy was kept."));
    else readVaultChunk();
    return true;
}

void LiveAccount::endOffline(const QString& message,bool committed,bool restorePage){
    if(!offlineJob_)return;
    auto job=std::move(offlineJob_);
    syncPauseRequested_=false;
    scheduledSyncRunning_=false;
    if(!committed)offline_.discard(job->copy.files);
    if(!restorePage||!committed||!active())offlineSelection_.clear();
    if(!restorePage)return;
    if(!active()){
        id_=job->returnFolder;
        viewMode_=job->returnView;
        viewTerm_=job->returnTerm;
        offset_=job->returnOffset;
        entries_.clear();
        syncViewNeedsRestore_=true;
        append(message);
        return;
    }

    if (!offlineSelection_.isEmpty()) {
        id_=job->returnFolder;
        viewMode_=job->returnView;
        viewTerm_=job->returnTerm;
        offset_=job->returnOffset;
        startOffline(offlineSelection_.dequeue());
        if (offlineJob_) return;
        offlineSelection_.clear();
    }
    // Restore the view that was open before the worker browsed the sync target.
    if(!job->returnView.isEmpty())requestView(job->returnView,job->returnTerm,job->returnOffset);
    else if(!job->returnFolder.isEmpty())requestFolder(job->returnFolder,job->returnOffset);
    else requestFolder(QStringLiteral("ROOT"),0);
    append(message);
}
