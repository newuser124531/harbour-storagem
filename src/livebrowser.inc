// Worker replies and browser navigation, included in liveaccount.cpp.
void LiveAccount::receive(QProcess* p,bool exited){
    if(process_!=p)return;
    if(p->bytesAvailable()>qint64(mf::drive::maxFrame)-output_.size()){stop(tr("Worker reply exceeded limit."));return;}
    // Defer page processing and local file publication while the app is hidden.
    // One bounded response may wait in QProcess until the user returns.
    if(!foreground()&&!backgroundCommand(expected_)&&!(syncing()&&canRunBackgroundSync())&&
       !(exited&&(expected_==LogoutReply||expected_==SessionReply||expected_==SwitchReply)))return;
    output_.append(p->readAllStandardOutput());
    if (readReconnectProgress() || readReconnectTiming()) return;
    if(handleUploadAdmission(exited)||handleAccountAccessReply(exited)||handleAccountReply(exited)||handleSharingReply(exited)||handleSyncReply(exited)||
       handleFileRequestReply(exited)||handleFileRequestCatalogReply(exited)||handleMediaReply(exited)||
       handleVaultReply(exited)||handleCloudReply(exited)||handleQueuedUploadReply(exited)||
       handleTransferBatchReply(exited)||handleFolderUploadCheck(exited)||handleQueueUploadCheck(exited))return;
    std::string expect;
    if(expected_==ReadyReply)expect="READY\n";else if(expected_==PageReply)expect="DRIVE-PAGE";else if(expected_==LogoutReply)expect="REVOKED\n";
    else if(expected_==DownloadReply){
        const QByteArray success("DOWNLOAD-OK\n"),refused("DOWNLOAD-REFUSED\n"),failed("DOWNLOAD-FAILED\n");
        if(success.startsWith(output_))expect=success.toStdString();
        else if(refused.startsWith(output_))expect=refused.toStdString();
        else if(failed.startsWith(output_)){if(output_==failed)stop(tr("File transfer failed or timed out; nothing published."));return;}
        else{stop(tr("Unexpected download reply."));return;}
    }
    else if(expected_==UploadReply||expected_==FolderReply||expected_==ManageReply){
        const QByteArray prefix=expected_==UploadReply?"UPLOAD-":expected_==FolderReply?"MKDIR-":"MANAGE-";
        const QByteArray success=prefix+"OK\n",refused=prefix+"REFUSED\n",failed=prefix+"FAILED\n";
        if(success.startsWith(output_))expect=success.toStdString();
        else if(refused.startsWith(output_))expect=refused.toStdString();
        else if(failed.startsWith(output_)){if(output_==failed)stop(tr("Cloud change not confirmed."));return;}
        else if(expected_==ManageReply&&managementAction_=="SHARE-PICK"){
            const QByteArray prefix("SHARE-MOVE-ROOT ");
            if(!prefix.startsWith(output_)&&!output_.startsWith(prefix)){stop(tr("Invalid shared move reply."));return;}
            if(output_.size()>prefix.size()+17||exited){stop(tr("Invalid shared move reply."));return;}
            if(!output_.endsWith('\n'))return;
            const auto root=output_.mid(prefix.size(),output_.size()-prefix.size()-1);
            if(!mf::drive::id(root.toStdString())){stop(tr("Invalid shared move destination."));return;}
            deadline_.stop();expected_=None;managementAction_.clear();wipe(output_);status_.clear();
            emit sharedMoveReady(QString::fromLatin1(root));emit changed();return;
        }
        else if(expected_==ManageReply&&(managementAction_=="PASTE"||managementBatchItems_.size()>1)){
            const QByteArray skipped("MANAGE-SKIPPED ");
            if(managementAction_=="PASTE"&&(skipped.startsWith(output_)||output_.startsWith(skipped))){
                if(output_.size()>skipped.size()+7){stop(tr("Invalid paste counts."));return;}
                if(!output_.endsWith('\n'))return;
                const auto counts=output_.mid(skipped.size(),output_.size()-skipped.size()-1).split(' ');
                if(counts.size()!=2){stop(tr("Invalid paste counts."));return;}
                const int done=counts.at(0).toInt(), skippedCount=counts.at(1).toInt(), total=pickIds_.size();
                if(done<0||done>total||skippedCount<1||skippedCount>total-done||
                   counts.at(0)!=QByteArray::number(done)||counts.at(1)!=QByteArray::number(skippedCount)){
                    stop(tr("Invalid paste counts."));return;
                }
                expected_=None;deadline_.stop();managementAction_.clear();wipe(output_);
                pickLabel_.clear();pickIds_.clear();pickFolder_.clear();
                refresh();
                append(tr("%1 placed, %2 skipped, %3 unprocessed.").arg(done).arg(skippedCount).arg(total-done-skippedCount));
                return;
            }
            const QByteArray partial("MANAGE-PARTIAL ");
            if(partial.startsWith(output_))return;
            if(!output_.startsWith(partial)||output_.size()>partial.size()+3){
                stop(tr("Unexpected paste reply."));return;
            }
            if(!output_.endsWith('\n'))return;
            bool valid=false;
            const auto digits=output_.mid(partial.size(),output_.size()-partial.size()-1);
            const int count=digits.toInt(&valid);
            const bool pasted=managementAction_=="PASTE";
            const auto items=managementBatchItems_;
            const int total=pasted?pickIds_.size():items.size();
            if(!valid||digits!=QByteArray::number(count)||count<1||count>=total){stop(tr("Invalid completed item count."));return;}
            expected_=None;deadline_.stop();managementAction_.clear();wipe(output_);
            managementBatchItems_.clear();
            const auto message=tr("%1 of %2 items updated. Review the remaining items before retrying.").arg(count).arg(total);
            if(pasted){pickLabel_.clear();pickIds_.clear();pickFolder_.clear();}
            if(items.isEmpty())refresh();
            else {
                emit batchItemsCompleted(id_,viewMode_,viewTerm_,items.mid(0,count),message);
                const QStringList remaining(items.mid(count));
                if(viewMode_.isEmpty())requestFolder(id_,0,&remaining);
                else requestView(viewMode_,viewTerm_,0,&remaining);
            }
            append(message);
            return;
        }
        else{stop(tr("Unexpected cloud mutation reply."));return;}
    }
    else if(expected_==LoginReply){
        const QByteArray active("ACTIVE\n"),mfa("MFA\n"),failed("LOGIN-FAILED\n");
        const QByteArray expired("RESUME-EXPIRED\n"),unavailable("RESUME-UNAVAILABLE\n");
        const QByteArray treeUnavailable("RESUME-TREE-UNAVAILABLE\n");
        if (active.startsWith(output_)) expect=active.toStdString();
        else if (!restoringSaved_ && mfa.startsWith(output_)) expect=mfa.toStdString();
        else if (!restoringSaved_ && failed.startsWith(output_)) {
            if (output_==failed) stop(tr("Login or node fetch not confirmed."));
            return;
        } else if (savedTreeLoading_ && treeUnavailable.startsWith(output_)) {
            if (output_ == treeUnavailable) {
                traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_TREE_UNAVAILABLE"));
                stop(tr("Signed in to MEGA, but the file tree could not be loaded. Try again."), false, true);
            }
            return;
        } else if (restoringSaved_ && (expired.startsWith(output_) || unavailable.startsWith(output_))) {
            if (output_==expired) {
                OfflineVault::discardNodeCache(remembered_.profile());
                append(QStringLiteral("DRIVEFISH_SAVED_SESSION_EXPIRED"),false);
                stop(tr("The saved MEGA session has expired. Choose Sign in with password to reconnect."),false,true);
            } else if (output_==unavailable) {
                // A remote error or timeout does not establish that the local snapshot is invalid.
                append(QStringLiteral("DRIVEFISH_SAVED_SESSION_UNAVAILABLE"),false);
                stop(tr("Could not reconnect to MEGA. Check your connection and retry."),false,true);
            }
            return;
        } else {stop(tr("Unexpected login reply."));return;}
    }
    const auto result=mf::inspectReply(expect,output_.toStdString(),started_,exited);
    if(result==mf::Reply::Invalid){stop(tr("Unexpected worker reply."));return;}if(result==mf::Reply::Wait)return;
    const auto kind=expected_;expected_=None;deadline_.stop();
    if(kind==DownloadReply||kind==UploadReply)clearProgress();
    const bool cancelled = cancelRequested_ && (output_ == "DOWNLOAD-REFUSED\n" || output_ == "UPLOAD-REFUSED\n");
    if (kind == DownloadReply || kind == UploadReply) cancelRequested_ = false;
    if(kind==ReadyReply){phase_=Ready;notify(QStringLiteral("DRIVEFISH_WORKER_READY"),QString());if(!pendingLogin_.isEmpty()){wipe(output_);submitPendingLogin();return;}}
    else if(kind==LoginReply){
        if(output_=="MFA\n"){
            phase_=Mfa;
            notify(tr("MEGA MFA required."),tr("Enter your authentication code."));
        }else{
            const bool restored = restoringSaved_;
            restoringSaved_ = false;
            savedTreeLoading_ = false;
            usingSavedSession_ = restored;
            phase_=Active;
            wipe(output_);
            status_.clear();
            if (restored) storageStatus_ = offline_.ready() ? tr("Saved sign-in and encrypted offline storage unlocked.") :
                                                           tr("Signed in. Encrypted offline storage could not be opened.");
            if (reconnectClock_.isValid()) reconnectAccountAt_ = reconnectClock_.elapsed();
            requestAccount(AccountQuery::InitialIdentity);
            append(restored ? QStringLiteral("DRIVEFISH_SAVED_SESSION_CONNECTED") :
                               QStringLiteral("DRIVEFISH_LOGIN_CONNECTED"),false);
            return;
        }
    }
    else if(kind==PageReply&&offlineJob_){
        if(output_=="DRIVE-ERROR\n"){wipe(output_);endOffline(tr("A folder changed or could not be read."));return;}
        if(!acceptPage()){stop(tr("Invalid directory reply during sync."));return;}
        wipe(output_);
        offlinePage();
        return;
    }
    else if(kind==PageReply){
        const bool unavailable = output_ == "DRIVE-ERROR\n";
        const bool firstReconnectFolder = reconnectRootPending_ && requested_ == "ROOT";
        if (unavailable) {
            entries_.clear(); browserEntries_.clear(); browserRows_.clear(); browserSelection_.clear(); browserPages_=browserStart_=0;
            title_.clear(); id_.clear(); parent_.clear(); offset_=total_=0;
            viewMode_.clear(); viewTerm_.clear(); requestedView_.clear(); requestedTerm_.clear();incomingAccess_.clear();
        } else if (!acceptPage()) {
            stop(tr("Invalid directory reply."));
            return;
        }
        wipe(output_);
        if (sharedUpload_) continueSharedFiles();
        else if (!deviceUploadDestination_.isEmpty()) {
            if (unavailable) stopDeviceUpload();
            else advanceDeviceUpload();
        }
        else if (unavailable) append(tr("View unavailable; reopen the cloud drive."));
        else append(QStringLiteral("DRIVEFISH_DIRECTORY_LOADED"),false);
        if (firstReconnectFolder) finishReconnect(!unavailable);
        if (!unavailable && !initialFolderOpened_) {
            initialFolderOpened_ = true;
            refreshAccount();
        }
        return;
    }
    else if ((kind == DownloadReply || kind == UploadReply) && queuedTransfer_) {
        const bool download=kind==DownloadReply;
        const bool complete=output_==(download?"DOWNLOAD-OK\n":"UPLOAD-OK\n");
        wipe(output_);
        finishQueuedTransfer(complete,cancelled?tr("Transfer cancelled."):
            download?tr("Download refused."):tr("Upload refused. Check the source and the destination folder."));
        return;
    }
    else if(kind==DownloadReply&&folderSync_){
        const bool complete=output_=="DOWNLOAD-OK\n";
        wipe(output_);
        syncPairDownloaded(complete);
        return;
    }
    else if(kind==DownloadReply&&offlineJob_){
        const bool complete=output_=="DOWNLOAD-OK\n";
        wipe(output_);
        offlineDownload(complete);
        return;
    }
    else if(kind==DownloadReply&&comparisonPending_){
        const bool complete=output_=="DOWNLOAD-OK\n";
        wipe(output_);finishSyncComparison(complete);return;
    }
    else if (kind == DownloadReply && previewAfterDownload_) {
        const bool complete = output_ == "DOWNLOAD-OK\n";
        wipe(output_);
        finishCloudPreview(complete, cancelled);
        return;
    }
    else if(kind==DownloadReply){
        const bool waiting=!cancelled&&output_=="DOWNLOAD-REFUSED\n"&&deferSavedDownload();
        if(cancelled){
            recordTransfer(true,false,tr("Cancelled"));
            append(resumedDownloadStage_.isEmpty()?tr("Transfer cancelled."):
                tr("Transfer stopped. Save the same file with Keep download progress to continue."));
        }
        else if(output_=="DOWNLOAD-REFUSED\n"){
            if(waiting)append(tr("The download will continue when the connection returns."));
            else {recordTransfer(true,false,tr("Refused"));append(tr("Download refused: file changed, limit reached, or insufficient storage."));}
        }
        else if(cache_){
            const QString source=cache_->path()+QLatin1Char('/')+QString::fromLatin1(mf::download::payload);
            const auto directory=downloadFolder_.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::DownloadLocation):
                downloadFolder_;
            auto saved=mf::download::Save::Error;
            if(!resumedDownloadStage_.isEmpty()){
                saved=publishLargeDownload(resumedDownloadStage_,directory,downloadName_,downloadBytes_);
                if(saved==mf::download::Save::Complete){
                    const auto stage=QFile::encodeName(resumedDownloadStage_);
                    const auto payload=stage+'/'+mf::download::payload;
                    if(unlink(payload.constData())||rmdir(stage.constData()))
                        append(tr("The file was saved. The private download progress folder could not be removed."),false);
                }
            }else if(savedDownloadStage_){
                saved=publishLargeDownload(savedDownloadStage_->path(),directory,downloadName_,downloadBytes_);
            }else{
                if(!directory.isEmpty()&&(downloadFolder_.isEmpty()||approvedDeviceDirectory(directory)))
                    saved=publishDownload(source,directory,downloadName_,downloadBytes_,openAfterDownload_||shareAfterDownload_);
                if(!QFile::remove(source)){stop(tr("Could not clear private download staging."));return;}
            }
            if(saved==mf::download::Save::Complete){
                transferName_=downloadName_;
                transferSource_=QDir(directory).filePath(downloadName_);
                const auto message=downloadFolder_.isEmpty()?tr("Saved in Downloads."):tr("Saved in the selected folder.");
                recordTransfer(true,true,message);
                append(message);
                if (shareAfterDownload_) {
                    if (active()) emit shareLocalFile(QDir(directory).filePath(downloadName_));
                } else if(openAfterDownload_){
                    const auto name=downloadName_;
                    QTimer::singleShot(0,this,[this,name]{
                        if(active()&&!openDownload(name))append(tr("Saved in Downloads, but no viewer could open this file."));
                    });
                }
            }
            else if(saved==mf::download::Save::Exists){recordTransfer(true,false,tr("Existing file preserved"));append(tr("A file with that name already exists in the destination folder."));}
            else {recordTransfer(true,false,tr("Could not save"));append(tr("Unable to save the completed file. Check the folder and available space."));}
        }
        savedDownloadStage_.reset();
        resumedDownloadStage_.clear();
        if(!waiting&&!activeSavedDownload_.isEmpty()&&deferredDownload()==activeSavedDownload_)
            clearDeferredDownload();
        activeSavedDownload_.clear();
        downloadName_.clear();downloadFolder_.clear();downloadBytes_=0;openAfterDownload_=false;shareAfterDownload_=false;
    }
    else if(kind==UploadReply||kind==FolderReply){
        const int editedPreview = kind == UploadReply ? previewEditUpload_ : 0;
        if (kind == UploadReply) previewEditUpload_ = 0;
        if(kind==UploadReply)finishUploadProgress(output_=="UPLOAD-OK\n");
        if(kind==UploadReply&&!clearUploadSnapshot()){
            stop(tr("Could not remove private upload staging file; inspect the cloud destination before retrying."));return;
        }
        if(output_=="UPLOAD-OK\n"||output_=="MKDIR-OK\n"){
            const auto folder=id_;entries_.clear();id_.clear();parent_.clear();title_.clear();offset_=total_=0;
            if(kind==UploadReply) {
                recordTransfer(false,true,tr("Cloud file confirmed"));
                if (sharedUpload_ && !sharedPaths_.isEmpty()) {
                    sharedPaths_.removeFirst();
                    if (!persistUploadBatch()) {
                        sharedUpload_ = false;
                        sharedDestination_.clear();
                        stop(tr("Upload completed but the protected queue checkpoint failed."));
                        return;
                    }
                    if (sharedPaths_.isEmpty()) {
                        sharedUpload_ = false;
                        sharedDestination_.clear();
                        sharedTextRam_.reset();
                        queuedUploadFolder_.clear();
                        queuedUploadLabel_.clear();
                        sharedUploadMessage_ = tr("Upload complete.");
                    }
                }
            }
            // Request the folder before notifying the UI so it cannot start a competing browse.
            wipe(output_);
            if(editedPreview) {
                // A preview can have been opened from Offline or from a virtual view.
                id_ = folder;
                refresh();
            } else if(viewMode_=="SHARED")refresh();else list(folder,0);
            append(kind==UploadReply?tr("Upload complete."):tr("Folder created."));
            if (editedPreview) emit previewEditSaved(editedPreview);
            return;
        }
        if (kind == UploadReply && sharedUpload_) {
            recordTransfer(false,false,tr("Refused"));
            sharedUpload_ = false;
            sharedDestination_.clear();
            wipe(output_);
            setSharedUploadMessage(cancelled ? tr("Transfer cancelled.") :
                tr("Upload refused. Check for a file with the same name and try again."));
            return;
        }
        if(kind==UploadReply) {
            recordTransfer(false,false,tr("Refused"));
            sharedUpload_ = false;
            sharedDestination_.clear();
            stopDeviceUpload();
        }
        append(cancelled ? tr("Transfer cancelled.") :
            tr("Cloud change not confirmed."));
    }
    else if(kind==ManageReply){
        const QString action=managementAction_;
        const auto batch=managementBatchItems_;
        managementBatchItems_.clear();
        if(action=="SHARE-PICK"){
            sharedMoveId_.clear();sharedMoveFolder_.clear();managementAction_.clear();wipe(output_);
            append(tr("Could not locate a writable root for this share."));return;
        }
        if(action=="PICK"||action=="DROP-PICK"){
            if(output_=="MANAGE-OK\n"){
                if(action=="PICK"){pickLabel_=nextPickLabel_;pickIds_=nextPickIds_;pickFolder_=nextPickFolder_;pickCopy_=nextPickCopy_;pickSingle_=nextPickSingle_;notify(QStringLiteral("DRIVEFISH_CLIPBOARD_FILLED"),QString());}
                else{pickLabel_.clear();pickIds_.clear();pickFolder_.clear();pickSingle_.clear();notify(QStringLiteral("DRIVEFISH_CLIPBOARD_CLEARED"),QString());}
            }else append(tr("The selected item is no longer available."));
            nextPickLabel_.clear();nextPickIds_.clear();nextPickFolder_.clear();nextPickSingle_.clear();managementAction_.clear();wipe(output_);emit changed();return;
        }
        if(output_=="MANAGE-OK\n"){
            if(action=="TRASH-FOLDER"){
                const auto folder=id_, parent=parent_;
                managementAction_.clear();
                wipe(output_);
                requestFolder(parent,0);
                emit currentFolderTrashed(folder,parent);
                append(tr("Moved to Rubbish Bin."));
                return;
            }
            if(!batch.isEmpty())emit batchItemsCompleted(id_,viewMode_,viewTerm_,batch,QString());
            if(action=="SHARE-PASTE"){sharedMoveId_.clear();sharedMoveFolder_.clear();}
            const int pasted=action=="PASTE"?pickIds_.size():0;
            if(action=="PASTE"){pickLabel_.clear();pickIds_.clear();pickFolder_.clear();}
            const auto folder=id_;entries_.clear();id_.clear();parent_.clear();title_.clear();offset_=total_=0;
            if(action.startsWith("RUBBISH-")){
                const auto message=action=="RUBBISH-EMPTY"?tr("Rubbish Bin emptied."):
                    action=="RUBBISH-PURGE"?tr("Selected items permanently deleted."):tr("Selected items restored.");
                append(message);
            }else if(action=="ALBUM-ADD")append(tr("Item added to album."));
            else if(action=="ALBUM-REMOVE")append(tr("Item removed from album."));
            else append(action=="PASTE"?tr("%n item(s) placed in this folder.",nullptr,pasted):action=="RENAME"||action=="RENAME-FOLDER"?tr("Renamed."):action=="COPY"?tr("Copied."):action=="MOVE"||action=="SHARE-PASTE"?tr("Moved."):action=="FAVOURITE"?tr("Favourites updated."):action=="RESTORE"?tr("Restored."):tr("Moved to Rubbish Bin."));
            managementAction_.clear();wipe(output_);
            if(!viewMode_.isEmpty())requestView(viewMode_,viewTerm_,0);else list(folder,0);return;
        }
        managementAction_.clear();
        append(action=="BATCH"||action.startsWith("ALBUM-")?
            tr("MEGA refused the operation. Check the item, permissions, and destination."):
            tr("Cloud change refused: name collision, changed item, or unavailable destination."));
    }
    else if(kind==LogoutReply){
        const bool revokeSaved = usingSavedSession_;
        stop(tr("Signed out of MEGA."),true);
        if (revokeSaved) {
            OfflineVault::discardNodeCache(remembered_.profile());
            remembered_.markRevoked();
        }
        qInfo("DRIVEFISH_REMOTE_LOGOUT_COMPLETE");
        return;
    }
    wipe(output_);emit changed();
}
QString LiveAccount::driveRange()const{
    if(id_.isEmpty())return {};
    if(!total_)return tr("No items");
    const int end=qMin(total_,browserStart_+browserPages_*int(mf::drive::pageSize));
    if(!viewMode_.isEmpty()&&viewMode_!="RUBBISH"&&end<total_)
        return tr("%1–%2 · more results").arg(browserStart_+1).arg(end);
    return tr("%1–%2 of %3 items").arg(browserStart_+1).arg(end).arg(total_);
}
bool LiveAccount::canAppendBrowserPage() const{return browserStart_+browserPages_*int(mf::drive::pageSize)<total_;}
int LiveAccount::selectionLimit() const{return int(mf::views::batchLimit);}
int LiveAccount::listingPageSize() const{return int(mf::drive::pageSize);}
bool LiveAccount::acceptPage(){
    mf::drive::Page page;if(!mf::drive::decode(output_.toStdString(),page))return false;
    if(requested_!="LOCATE"&&page.offset!=size_t(requestedOffset_))return false;
    if(requested_=="VIEW"){if(!mf::views::virtualPage(page)||page.parent!="-")return false;}
    else if(mf::views::virtualPage(page))return false;
    else if(requested_=="ROOT"){if(page.parent!="-")return false;}
    else if(requested_!="LOCATE"&&page.id!=requested_.toStdString())return false;
    QVariantList rows;
    rows.reserve(int(page.entries.size()));
    for (const auto& e : page.entries) {
        const auto name = displayName(e.name);
        const bool canDownload = !e.directory && e.size <= mf::download::maxSavedBytes &&
            mf::download::filename(QFile::encodeName(name).toStdString());
        QVariantMap row{{"id", QString::fromStdString(e.id)}, {"name", name}, {"directory", e.directory},
            {"bytes", QVariant::fromValue(qulonglong(e.size))}, {"canDownload", canDownload},
            {"canStage", canDownload && e.size <= mf::download::maxBytes},
            {"canSaveOffline", e.directory || (canDownload && e.size <= OfflineVault::maxFileBytes)}};
        QString detail=e.directory?tr("Folder"):(e.size>=1024*1024?tr("%1 MiB").arg(double(e.size)/(1024*1024),0,'f',1):e.size>=1024?tr("%1 KiB").arg(double(e.size)/1024,0,'f',1):tr("%1 bytes").arg(qulonglong(e.size)));
        if(e.metadata){
            row.insert(QStringLiteral("favourite"),e.favourite);
            row.insert(QStringLiteral("linked"),e.linked);
            if(e.directory){
                detail=tr("%1 folders · %2 files").arg(qulonglong(e.folders)).arg(qulonglong(e.files));
                row.insert(QStringLiteral("folderSummary"), true);
            }
            if(e.modified){const auto date=QDateTime::fromMSecsSinceEpoch(qint64(e.modified)*1000).date().toString(Qt::DefaultLocaleShortDate);
                row.insert(QStringLiteral("modifiedText"),date);if(!e.directory)detail+=QStringLiteral(" · ")+date;}
        }
        if (!e.shareAccess.empty()) {
            const auto access=e.shareAccess=="FULL"?tr("Full access"):e.shareAccess=="WRITE"?tr("Read and write"):tr("Read only");
            detail=e.shareOwner.empty()?access:displayName(e.shareOwner)+QStringLiteral(" · ")+access;
        }
        row.insert(QStringLiteral("detail"),detail);
        rows.append(row);
    }
    const auto folder=QString::fromStdString(page.id);
    if (!mf::views::virtualPage(page) && page.parent=="-") rootFolderId_=folder;
    const auto at=int(page.offset);
    const int pageSize=int(mf::drive::pageSize);
    const bool same=id_==folder&&viewMode_==requestedView_&&viewTerm_==requestedTerm_;
    const bool earlier=at+pageSize==browserStart_;
    const bool continuous=requestedScroll_&&!offlineJob_&&!browserRows_.isEmpty()&&same&&
        (earlier||at==browserStart_+browserPages_*pageSize);
    if(!continuous) {
        browserRows_.clear();
        if(!requestedScroll_||!same)browserSelection_.clear();
    }
    requestedScroll_=false;
    browserRows_.insert(at,rows);
    if(browserRows_.size()>int(mf::views::browseWindowPages)){
        if(earlier)browserRows_.erase(--browserRows_.end());else browserRows_.erase(browserRows_.begin());
    }
    browserStart_=browserRows_.firstKey();browserPages_=browserRows_.size();
    browserEntries_.clear();
    QSet<QString> shown;
    for(const auto& group:browserRows_)
        for(const auto& row:group){
            const auto id=row.toMap().value("id").toString();
            if(shown.contains(id))continue;
            shown.insert(id);browserEntries_.append(row);
        }
    incomingAccess_=QString::fromStdString(page.access);
    viewMode_=requestedView_;viewTerm_=requestedTerm_;entries_=rows;id_=folder;parent_=QString::fromStdString(page.parent);title_=displayName(page.name);offset_=int(page.offset);total_=int(page.total);return true;
}
void LiveAccount::list(const QString& folder,int offset){
    if(busy())return;
    requestFolder(folder,offset);
}
void LiveAccount::requestFolder(const QString& folder,int offset,const QStringList* selected){
    if((!active()&&!(offlineJob_&&syncAllowed()))||expected_!=None||offset<0)return;
    const auto savedSort=prefs_.folderView(folderPreferenceKey(folder),QStringLiteral("sort"),QStringLiteral("NAME")).toString();
    sort_=mf::views::order(savedSort.toStdString())?savedSort:QStringLiteral("NAME");
    QByteArray command="BROWSE "+folder.toLatin1()+" "+QByteArray::number(offset)+" "+sort_.toLatin1();
    std::string id,order;size_t parsed=0;if(!mf::views::browse(command.toStdString(),id,parsed,order))return;
    requested_=folder;requestedOffset_=offset;requestedView_.clear();requestedTerm_.clear();sendBrowserPage(command,15000,selected);
}
void LiveAccount::sendBrowserPage(QByteArray frame,int timeout,const QStringList* selected){
    requestedScroll_=selected!=nullptr;
    if(selected){
        browserSelection_=selectedBrowserEntries(*selected);
        QStringList ids;
        for(const auto& row:browserSelection_)ids.append(row.toMap().value("id").toString());
        frame="SCROLL "+(ids.isEmpty()?QByteArray("-"):ids.join(QLatin1Char(',')).toLatin1())+' '+frame;
    }
    localFiles_.clear();emit clearInput();frame+='\n';send(frame,PageReply,timeout);
}
void LiveAccount::root(){list(QStringLiteral("ROOT"),0);}
void LiveAccount::folder(const QString& id){if(!viewMode_.isEmpty())return;for(const auto& row:entries_){auto map=row.toMap();if(map.value(QStringLiteral("id")).toString()==id&&map.value(QStringLiteral("directory")).toBool()){list(id,0);return;}}}
void LiveAccount::revisitFolder(const QString& id){if(mf::drive::id(id.toStdString()))list(id,0);}
void LiveAccount::up(){if(hasParent())list(parent_,0);}
void LiveAccount::previous(){if(hasPrevious()){const auto offset=offset_-int(mf::drive::pageSize);if(viewMode_.isEmpty())list(id_,offset);else requestView(viewMode_,viewTerm_,offset);}}
void LiveAccount::previousBrowserWindow(){
    if(browserStart_<=0||busy())return;
    const auto offset=qMax(0,browserStart_-int(mf::views::browseWindowPages*mf::drive::pageSize));
    if(viewMode_.isEmpty())list(id_,offset);else requestView(viewMode_,viewTerm_,offset);
}
void LiveAccount::next(){if(hasNext()){const auto offset=offset_+int(mf::drive::pageSize);if(viewMode_.isEmpty())list(id_,offset);else requestView(viewMode_,viewTerm_,offset);}}
void LiveAccount::scrollBrowser(bool forward,const QStringList& selected){
    if(!active()||busy()||id_.isEmpty()||browserRows_.isEmpty())return;
    const auto page=int(mf::drive::pageSize);
    const int next=forward?browserStart_+browserPages_*page:browserStart_-page;
    if(next<0||next>=total_)return;
    if(viewMode_.isEmpty())requestFolder(id_,next,&selected);else requestView(viewMode_,viewTerm_,next,&selected);
}
void LiveAccount::copyReport(){if(auto* c=QGuiApplication::clipboard())c->setText(report());}

void LiveAccount::copyNode(const QString& id,const QString& target){manage("COPY "+id.toLatin1()+" "+target.toLatin1(),QStringLiteral("COPY"));}
bool LiveAccount::displayed(const QString& id)const{
    if(id_.isEmpty()||!mf::drive::id(id.toStdString()))return false;
    return !selectedBrowserEntries(QStringList{id}).isEmpty();
}
QVariantList LiveAccount::selectedBrowserEntries(const QStringList& ids) const
{
    if(!active()||id_.isEmpty()||ids.isEmpty()||ids.size()>selectionLimit())return {};
    QSet<QString> wanted;
    wanted.reserve(ids.size());
    for(const auto& id:ids)wanted.insert(id);
    QVariantList rows;
    rows.reserve(wanted.size());
    for (const auto* source : {&browserEntries_, &browserSelection_}) {
        for (const auto& row : *source) {
            if (!wanted.remove(row.toMap().value("id").toString())) continue;
            rows.append(row);
            if (wanted.isEmpty()) return rows;
        }
    }
    return rows;
}
void LiveAccount::extraManagement(QByteArray command,const QString& action,int timeout,const QStringList& items){
    if(!active()||busy()||id_.isEmpty())return;
    managementBatchItems_=items;
    managementAction_=action;command+='\n';localFiles_.clear();emit clearInput();send(command,ManageReply,timeout);
    if(expected_!=ManageReply)return;
    if(action=="BATCH")append(QCoreApplication::translate("ItemActionsPage","Moving to Rubbish Bin"));
    else if(action=="ALBUM-REMOVE")append(QCoreApplication::translate("ItemActionsPage","Removing from album"));
    else append(LiveAccount::tr("Updating selected cloud item(s). Keep Newuser Storage M open."));
}
void LiveAccount::favourite(const QString& id,bool value){
    if(!displayed(id)||viewMode_==QStringLiteral("RUBBISH"))return;
    extraManagement((value?QByteArray("FAVOURITE "):QByteArray("UNFAVOURITE "))+id.toLatin1(),QStringLiteral("FAVOURITE"),35000);
}
void LiveAccount::favouriteMany(const QStringList& ids,bool value)
{
    if(!canMutate()||ids.isEmpty()||ids.size()>selectionLimit())return;
    QByteArray command=value?QByteArray("FAVOURITE-MANY ON"):QByteArray("FAVOURITE-MANY OFF");
    QSet<QString> seen;
    for(const auto& id:ids){
        if(!displayed(id)||seen.contains(id))return;
        seen.insert(id);
        command.append(' ').append(id.toLatin1());
    }
    extraManagement(command,QStringLiteral("FAVOURITE"),35000*ids.size(),ids);
}
void LiveAccount::restore(const QString& id,bool toRoot){
    if(!displayed(id)||viewMode_!=QStringLiteral("RUBBISH"))return;
    extraManagement("RESTORE "+id.toLatin1()+(toRoot?" ROOT":" ORIGINAL"),QStringLiteral("RESTORE"),35000);
}
void LiveAccount::changeRubbish(const QStringList& ids,const QString& action)
{
    if(!active()||busy()||viewMode_!="RUBBISH"||ids.isEmpty()||ids.size()>selectionLimit())return;
    const bool purge=action=="PURGE";
    if(!purge&&action!="ROOT"&&action!="ORIGINAL")return;
    QByteArray command=purge?QByteArray("RUBBISH-PURGE"):QByteArray("RUBBISH-RESTORE ")+action.toLatin1();
    QSet<QString> seen;
    for(const auto& id:ids){
        if(!displayed(id)||seen.contains(id))return;
        seen.insert(id);
        command.append(' ').append(id.toLatin1());
    }
    extraManagement(command,purge?QStringLiteral("RUBBISH-PURGE"):QStringLiteral("RUBBISH-RESTORE"),35000*ids.size(),ids);
}
void LiveAccount::emptyRubbish()
{
    if(viewMode_!="RUBBISH"||total_<=0)return;
    extraManagement(QByteArray("RUBBISH-EMPTY"),QStringLiteral("RUBBISH-EMPTY"),35000);
}
bool LiveAccount::canTrash() const
{
    return active()&&!busy()&&!id_.isEmpty()&&
        (viewMode_.isEmpty()||mf::views::mediaCollection(viewMode_.toStdString()));
}
void LiveAccount::trashMany(const QStringList& ids){
    if(!canTrash()||ids.isEmpty()||ids.size()>selectionLimit())return;
    QByteArray command("TRASHMANY");for(const auto& id:ids){if(!displayed(id))return;command+=' ';command+=id.toLatin1();}
    std::vector<std::string> parsed;if(!mf::views::batch(command.toStdString(),parsed))return;
    extraManagement(command,QStringLiteral("BATCH"),35000*ids.size(),ids);
}
void LiveAccount::renameCurrentFolder(const QString& folder,const QString& name)
{
    if(!canMutate()||folder!=id_||!hasParent()||!safeName(name)||name==title_)return;
    extraManagement(QByteArray("FOLDER-SELF RENAME ")+folder.toLatin1()+' '+name.toUtf8().toHex(),
                    QStringLiteral("RENAME-FOLDER"),35000);
}
void LiveAccount::trashCurrentFolder(const QString& folder)
{
    if(!canMutate()||folder!=id_||!hasParent())return;
    extraManagement(QByteArray("FOLDER-SELF TRASH ")+folder.toLatin1(),QStringLiteral("TRASH-FOLDER"),35000);
}
QString LiveAccount::sortLabel()const{
    if(sort_=="DESC")return tr("Name Z-A");
    if(sort_=="SIZE")return tr("Size (largest first)");
    if(sort_=="NEWEST")return tr("Modified (newest first)");
    return tr("Name A-Z");
}
QString LiveAccount::folderPreferenceKey(const QString& folder) const
{
    if (accountIdentity_.isEmpty() || folder.isEmpty()) return {};
    const auto id=folder==rootFolderId_?QStringLiteral("ROOT"):folder;
    return QString::fromLatin1(QCryptographicHash::hash(accountIdentity_.toUtf8()+'\n'+id.toLatin1(),
                                                       QCryptographicHash::Sha256).toHex());
}
bool LiveAccount::folderGrid() const
{
    return prefs_.folderView(folderPreferenceKey(id_),QStringLiteral("grid"),prefs_.grid()).toBool();
}
void LiveAccount::setFolderGrid(bool grid)
{
    if (!canMutate()) return;
    prefs_.setFolderView(folderPreferenceKey(id_),QStringLiteral("grid"),grid);
    emit changed();
}
void LiveAccount::setSort(const QString& order)
{
    if (!canMutate() || !mf::views::order(order.toStdString())) return;
    prefs_.setFolderView(folderPreferenceKey(id_),QStringLiteral("sort"),order);
    list(id_,0);
}
void LiveAccount::cycleSort(){
    if(!canMutate())return;
    setSort(sort_=="NAME"?"DESC":sort_=="DESC"?"SIZE":sort_=="SIZE"?"NEWEST":"NAME");
}
void LiveAccount::requestView(const QString& kind,const QString& term,int offset,const QStringList* selected){
    if(!active()||busy()||offset<0)return;
    // Copy inputs before clearInput may reset the QML fields or any previous view.
    const QByteArray value=kind=="SEARCH"?(term.startsWith(':')?term.mid(1).toLatin1():term.toUtf8().toHex()):
        (kind=="SHARED"||kind=="ALBUM")?term.toLatin1():QByteArray("-");
    QByteArray command="VIEW "+kind.toLatin1()+" "+value+" "+QByteArray::number(offset);
    mf::views::Query parsed;if(!mf::views::request(command.toStdString(),parsed)){append(tr("Enter a search term of at most 128 UTF-8 bytes."));return;}
    requested_=QStringLiteral("VIEW");requestedView_=kind;requestedTerm_=term;requestedOffset_=offset;
    sendBrowserPage(command,30000,selected);
}
QString LiveAccount::searchParameters(const QString& term,const QString& scope,const QString& nodes,
                                      int category,int days,int minimumMiB,int label,bool description) const
{
    const auto text=term.trimmed().toUtf8();
    if(days<0||days>3650||minimumMiB<0||minimumMiB>1048576||text.size()>128)return {};
    const auto cutoff=days?QDateTime::currentMSecsSinceEpoch()/1000-qint64(days)*86400:0;
    const auto bytes=qint64(minimumMiB)*1024*1024;
    const QStringList fields={text.isEmpty()?QStringLiteral("-"):QString::fromLatin1(text.toHex()),
        scope,nodes,QString::number(category),QString::number(cutoff),QString::number(bytes),
        QString::number(label),description?QStringLiteral("DESCRIPTION"):QStringLiteral("NAME")};
    const auto token=fields.join(':');
    mf::views::Query parsed;
    return mf::views::request("VIEW SEARCH "+token.toStdString()+" 0",parsed)?QLatin1Char(':')+token:QString();
}
void LiveAccount::openView(const QString& kind,const QString& term){requestView(kind,term.trimmed(),0);}
void LiveAccount::locate(const QString& id){
    if(!active()||busy()||viewMode_.isEmpty()||viewMode_=="RUBBISH"||!displayed(id))return;
    requested_=QStringLiteral("LOCATE");requestedView_.clear();requestedTerm_.clear();sort_=QStringLiteral("NAME");requestedOffset_=0;requestedScroll_=false;
    QByteArray command="LOCATE "+id.toLatin1()+"\n";emit clearInput();send(command,PageReply,30000);
}
void LiveAccount::refresh(){if(!active()||busy())return;if(!viewMode_.isEmpty())requestView(viewMode_,viewTerm_,0);else list(id_.isEmpty()?QStringLiteral("ROOT"):id_,0);}

void LiveAccount::pick(const QString& id,bool copy){
    pickMany(QStringList{id},copy);
}
void LiveAccount::pickMany(const QStringList& ids,bool copy){
    if(!canMutate()||ids.isEmpty()||ids.size()>selectionLimit())return;
    QSet<QString> seen;
    QByteArray command(copy?"PICK COPY":"PICK MOVE");
    for(const auto& id:ids){
        if(!mf::drive::id(id.toStdString())||!displayed(id)||seen.contains(id))return;
        seen.insert(id);
        command.append(' ').append(id.toLatin1());
    }
    QString label;
    nextPickSingle_.clear();
    if(ids.size()==1){
        for(const auto& value:selectedBrowserEntries(ids)){
            const auto row=value.toMap();
            if(row.value("id").toString()==ids.first()){label=row.value("name").toString();nextPickSingle_=row;}
        }
        label=(copy?tr("Copy %1"):tr("Move %1")).arg(label);
    }else{
        label=copy?tr("Copy %n item(s)",nullptr,ids.size()):tr("Move %n item(s)",nullptr,ids.size());
    }
    nextPickIds_=ids;nextPickFolder_=id_;nextPickLabel_=label;nextPickCopy_=copy;
    extraManagement(command,QStringLiteral("PICK"),15000);
}
QVariantMap LiveAccount::pasteCollision() const
{
    if(!canPaste()||!clipboardSingle()||pickSingle_.isEmpty())return {};
    const auto name=pickSingle_.value("name");
    QVariantMap match;
    for(const auto& value:browserEntries_){
        const auto row=value.toMap();
        if(row.value("name")!=name)continue;
        if(!match.isEmpty()||row.value("directory")!=pickSingle_.value("directory"))return {};
        match=row;
    }
    return match;
}
void LiveAccount::paste(int collision,const QString& name){
    if(!canPaste()||collision<0||collision>5|| (collision>=3&&!clipboardSingle()))return;
    QByteArray command(collision==1?"PASTE SKIP":collision==2?"PASTE KEEP-BOTH":"PASTE");
    if(collision==3){
        if(!safeName(name))return;
        command="PASTE RENAME "+name.toUtf8().toHex();
    }else if(collision>=4){
        const auto match=pasteCollision();
        if(match.isEmpty()||match.value("directory").toBool()!=(collision==5))return;
        command=(collision==4?QByteArray("PASTE REPLACE "):QByteArray("PASTE MERGE "))+match.value("id").toString().toLatin1();
    }
    extraManagement(command,QStringLiteral("PASTE"),collision==5?1800000:35000*pickIds_.size());
}
void LiveAccount::dropPick(){
    if(!active()||busy()||pickLabel_.isEmpty())return;
    managementAction_=QStringLiteral("DROP-PICK");
    QByteArray command("DROP-PICK\n");send(command,ManageReply,15000);
}

void LiveAccount::pickSharedMove(const QString& id)
{
    if(!canRenameShared()||!displayed(id))return;
    sharedMoveId_=id;sharedMoveFolder_=viewTerm_;
    extraManagement("SHARE-PICK "+id.toLatin1(),QStringLiteral("SHARE-PICK"),15000);
}

bool LiveAccount::placeSharedMove()
{
    if(!canPlaceSharedMove())return false;
    extraManagement(QByteArray("SHARE-PASTE"),QStringLiteral("SHARE-PASTE"),35000);
    return expected_==ManageReply;
}
