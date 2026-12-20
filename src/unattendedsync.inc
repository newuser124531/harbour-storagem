bool LiveAccount::backgroundCommand(Expected expected)const
{
    if(!backgroundSyncMode()||!unattendedAuthorized_||unattendedEnding_)return false;
    if(expected==ReadyReply||expected==LoginReply||expected==AccountReply)return true;
    if(expected==CloudReply&&cloudAction_=="ACTIVITY-POLL")return unattendedReady_;
    return unattendedReady_&&folderSync_&&
        (expected==SyncPageReply||expected==SyncWriteReply||expected==DownloadReply);
}

void LiveAccount::runUnattended(bool watch)
{
    if(!backgroundSyncMode()||!prefs_.automaticSync()||!remembered_.backgroundEnabled()||
       remembered_.foregroundWaiting()||(prefs_.syncWifiOnly()&&!wifiAvailable())){
        finishUnattended(true);
        return;
    }
    if(!protectSavedMemory()){
        finishUnattended(false);
        return;
    }
    unattendedAuthorized_=true;
    unattendedWatch_=watch;
    unattendedClock_.start();
    unattendedTimer_.setInterval(1000);
    connect(&unattendedTimer_,&QTimer::timeout,this,&LiveAccount::checkUnattended);
    unattendedTimer_.start();
    remembered_.restore(false);
}

void LiveAccount::checkUnattended()
{
    if(remembered_.foregroundWaiting()){
        if(folderSync_){
            syncPauseRequested_=true;
            if(transferring()&&cache_)
                mf::progress::marker(mf::progress::path(QFile::encodeName(cache_->path()).toStdString(),
                                                       mf::progress::cancellation),true);
        }else finishUnattended(true);
        return;
    }
    if(idle()&&!remembered_.busy()&&!restoringSaved_){
        finishUnattended(false);
        return;
    }
    if(unattendedWatch_&&unattendedReady_&&!busy())advanceUnattended();
}

void LiveAccount::advanceUnattended()
{
    if(unattendedEnding_||busy())return;
    if(remembered_.foregroundWaiting()||!offline_.accepts(accountIdentity_)||
       (unattendedWatch_&&unattendedClock_.elapsed()>=40*60*1000)){
        finishUnattended(true);
        return;
    }
    if(!canStartSync()||(prefs_.syncWifiOnly()&&!wifiAvailable())){
        if(!unattendedWatch_)finishUnattended(true);
        return;
    }
    const auto watchTime=unattendedClock_.elapsed();
    if(unattendedNextAlerts_==0||(unattendedWatch_&&watchTime>=unattendedNextAlerts_)){
        unattendedNextAlerts_=watchTime+120000;
        pollAccountAlerts();
        if(expected_==CloudReply)return;
    }
    const auto now=QDateTime::currentMSecsSinceEpoch();
    const auto rules=offline_.syncRules();
    if(unattendedWatch_&&!unattendedWatchesReady_){
        unattendedWatchesReady_=true;
        // Seed nested paths at login so an already up-to-date pair can react
        // before its next scheduled scan. Later scans replace these candidates.
        int remaining=syncEntryLimit;
        for(auto rule=rules.begin();rule!=rules.end()&&remaining>0;++rule){
            const auto config=rule.value().toObject();
            if(config.value("paused").toBool()||config.value("camera").toBool()||
               config.value("downloadOnly").toBool())continue;
            const auto root=syncRoot(config);
            if(!exactDirectory(root,false))continue;
            QList<QPair<QString,int>> directories{{root,0}};
            auto& paths=syncWatchCandidates_[rule.key()];
            while(remaining>0&&!directories.isEmpty()){
                const auto directory=directories.takeFirst();
                QDirIterator entries(directory.first,QDir::Files|QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks);
                while(remaining>0&&entries.hasNext()){
                    const auto path=entries.next();
                    paths.insert(path);
                    --remaining;
                    if(directory.second<syncMaxDepth&&entries.fileInfo().isDir())
                        directories.append(qMakePair(path,directory.second+1));
                }
            }
        }
        rebuildSyncWatches(rules);
        if(cache_){
            connect(&unattendedRemoteWatcher_,&QFileSystemWatcher::directoryChanged,
                    this,&LiveAccount::noteRemoteSyncChange);
            unattendedRemoteWatcher_.addPath(cache_->path());
        }
        unattendedTimer_.setInterval(2000);
    }
    if(unattendedWatch_)noteRemoteSyncChange();
    const auto monotonic=syncChangeClock_.elapsed();
    bool eligible=false;
    for(auto rule=rules.begin();rule!=rules.end();++rule){
        const auto config=rule.value().toObject();
        if(config.value("paused").toBool()||
           (config.value("wifiOnly").toBool()&&!wifiAvailable())||
           (config.value("camera").toBool()&&config.value("chargingOnly").toBool()&&!chargerOn_))continue;
        eligible=true;
        const auto attempted=offlineAttempts_.value(rule.key());
        const auto updated=qMax(config.value("updated").toString().toLongLong(),attempted);
        const auto changed=dueLocalChanges_.value(rule.key(),-1);
        const bool changedDue=unattendedWatch_&&changed>=0&&changed<=monotonic&&
            (!attempted||now<attempted||now-attempted>=30000);
        if(!changedDue&&updated>0&&now>=updated&&now-updated<qint64(syncMinutes(config))*60000)continue;
        // Record an attempt even if the pair cannot start, for example when
        // its local directory is unavailable.
        offlineAttempts_.insert(rule.key(),now);
        scheduledSyncRunning_=true;
        runSyncPair(rule.key());
        if(syncing()||unattendedEnding_)return;
        scheduledSyncRunning_=false;
    }
    if(!unattendedWatch_||!eligible)finishUnattended(true);
}

void LiveAccount::finishUnattended(bool ok)
{
    if(unattendedEnding_)return;
    unattendedEnding_=true;
    unattendedTimer_.stop();
    remembered_.invalidate();
    if(process_)stop(QString(),false,true);
    offline_.lock();
    if(ok){
        if(unattendedCompleted_&&!unattendedWatch_)
            qInfo("DRIVEFISH_UNATTENDED_SYNC_COMPLETE %d",unattendedCompleted_);
    }else qWarning("DRIVEFISH_UNATTENDED_SYNC_STOPPED");
    QCoreApplication::exit(ok?0:1);
}
