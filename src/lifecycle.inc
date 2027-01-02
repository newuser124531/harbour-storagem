// Unlocked screen state is required for opt-in sync when the app is minimized.
bool LiveAccount::canRunBackgroundSync() const
{
    return prefs_.automaticSync() && prefs_.backgroundSync() &&
        displayKnown_ && lockKnown_ && !screenOff_ && !touchLocked_ &&
        getuid()!=0 && getuid()==geteuid() && getgid()==getegid();
}
bool LiveAccount::syncAllowed() const
{
    return sessionActive() && !screenOff_ && !touchLocked_ &&
        (!folderSync_ || !folderSync_->camera || !folderSync_->rule.value("chargingOnly").toBool() || chargerOn_) &&
        (!scheduledSyncRunning_ || !prefs_.syncWifiOnly() || wifiAvailable()) &&
        (foreground() || canRunBackgroundSync() ||
         (unattendedAuthorized_&&unattendedReady_&&!unattendedEnding_&&unattendedMayRun()));
}
bool LiveAccount::canStartSync() const
{
    return syncAllowed() && !busy() && offline_.accepts(accountIdentity_);
}
void LiveAccount::setupLifecycle(){
    backgroundTimer_.setSingleShot(true);
    connect(&backgroundTimer_,&QTimer::timeout,this,[this]{
        expireBackground(tr("Background session expired."));
    });
    if(!backgroundSyncMode()){
        connect(static_cast<QGuiApplication*>(QCoreApplication::instance()),&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState state){
            if (state == Qt::ApplicationActive) {
                if (handedOffPreview_) clearSystemPreview();
                resumeForeground();
                return;
            }
            if(state==Qt::ApplicationHidden||state==Qt::ApplicationSuspended){
                handedOffPreview_ = bool(systemPreview_);
                lockApp();
                if(appLocked_)return;
            }
            if(canRunBackgroundSync()){
                backgroundSince_=-1;
                backgroundTimer_.stop();
            }else if(backgroundSince_<0){
                backgroundSince_=QDateTime::currentMSecsSinceEpoch();
                backgroundTimer_.start(int(mf::lifecycle::backgroundLimitMs));
            }
            if(screenOff_||touchLocked_)expireBackground(tr("Screen locked or switched off."));
            emit changed();
        });
    }

    // MCE is a normal Sailfish system-bus service. Read/observe only;
    // do not request display or lock state changes and do not add privileges.
    auto bus=QDBusConnection::systemBus();
    const QString service=QStringLiteral("com.nokia.mce");
    const QString path=QStringLiteral("/com/nokia/mce/signal");
    const QString iface=QStringLiteral("com.nokia.mce.signal");
    const bool observeDevice = !backgroundSyncMode() || storeBuild();
    const bool display=!observeDevice||bus.connect(service,path,iface,QStringLiteral("display_status_ind"),this,SLOT(screenState(QString)));
    const bool lock=!observeDevice||bus.connect(service,path,iface,QStringLiteral("tklock_mode_ind"),this,SLOT(touchLockState(QString)));
    bus.connect(service,path,iface,QStringLiteral("charger_state_ind"),this,SLOT(chargerState(QString)));
    const auto queryCharger=[this,bus,service]{
        const auto revision=chargerRevision_;
        const auto message=QDBusMessage::createMethodCall(service,QStringLiteral("/com/nokia/mce/request"),
            QStringLiteral("com.nokia.mce.request"),QStringLiteral("get_charger_state"));
        auto* pending=new QDBusPendingCallWatcher(bus.asyncCall(message,2000),this);
        connect(pending,&QDBusPendingCallWatcher::finished,this,[this,revision](QDBusPendingCallWatcher* completed){
            const QDBusPendingReply<QString> reply=*completed;
            completed->deleteLater();
            if(!reply.isError()&&revision==chargerRevision_)chargerState(reply.value());
        });
    };
    auto* watcher=new QDBusServiceWatcher(service,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
    connect(watcher,&QDBusServiceWatcher::serviceOwnerChanged,this,[this,queryCharger](const QString&,const QString& previous,const QString& current){
        if(!backgroundSyncMode()&&!previous.isEmpty()&&previous!=current)expireBackground(tr("Screen-state service restarted."));
        displayKnown_=lockKnown_=false;
        screenOff_=touchLocked_=false;
        ++displayRevision_;++lockRevision_;
        chargerOn_=false;
        ++chargerRevision_;
        if(!current.isEmpty())queryCharger();
    });
    if(!display||!lock)append(tr("Screen-state signals unavailable; the five-minute background limit remains."),false);

    // Ignore a delayed initial query if a more recent broadcast was received.
    auto query=[this,bus,service](const QString& method,bool isDisplay){
        const unsigned revision=isDisplay?displayRevision_:lockRevision_;
        auto msg=QDBusMessage::createMethodCall(service,QStringLiteral("/com/nokia/mce/request"),QStringLiteral("com.nokia.mce.request"),method);
        auto* pending=new QDBusPendingCallWatcher(bus.asyncCall(msg,2000),this);
        connect(pending,&QDBusPendingCallWatcher::finished,this,[this,isDisplay,revision](QDBusPendingCallWatcher* completed){
            const QDBusPendingReply<QString> reply=*completed;
            completed->deleteLater();
            if(reply.isError())return;
            if(isDisplay&&revision==displayRevision_)screenState(reply.value());
            else if(!isDisplay&&revision==lockRevision_)touchLockState(reply.value());
        });
    };
    if(observeDevice){
        query(QStringLiteral("get_display_status"),true);
        query(QStringLiteral("get_tklock_mode"),false);
    }
    queryCharger();
}
void LiveAccount::chargerState(const QString& value)
{
    ++chargerRevision_;
    chargerOn_=value=="on";
    if(chargerOn_&&!backgroundSyncMode())QTimer::singleShot(0,this,&LiveAccount::scheduledSync);
}
void LiveAccount::screenState(const QString& value){
    ++displayRevision_;
    displayKnown_=value=="on"||value=="dim"||mf::lifecycle::screenOff(value.toStdString());
    if(!displayKnown_&&!foreground()){
        expireBackground(tr("Display state unavailable."));
        return;
    }
    if(value=="on"||value=="dim"){const bool wasOff=screenOff_;screenOff_=false;if(wasOff&&!touchLocked_)restoreSilently();return;}
    if(mf::lifecycle::screenOff(value.toStdString())){
        screenOff_=true;
        clearSystemPreview();
        if(appPasscodeEnabled())lockApp();else expireBackground(tr("Screen switched off."));
    }
}
void LiveAccount::touchLockState(const QString& value){
    ++lockRevision_;
    lockKnown_=value=="unlocked"||value=="silent-unlocked"||mf::lifecycle::touchLocked(value.toStdString());
    if(!lockKnown_&&!foreground()){
        expireBackground(tr("Lock state unavailable."));
        return;
    }
    if(value=="unlocked"||value=="silent-unlocked"){const bool wasLocked=touchLocked_;touchLocked_=false;if(wasLocked&&!screenOff_)restoreSilently();return;}
    if(mf::lifecycle::touchLocked(value.toStdString())){
        touchLocked_=true;
        clearSystemPreview();
        if(appPasscodeEnabled())lockApp();else expireBackground(tr("Screen locked."));
    }
}
void LiveAccount::expireBackground(const QString& reason){
    clearRememberedTree();
    cancelProfileCleanup();
    emit protectedContentClosed();
    const bool release=remembered_.backgroundEnabled();
    journalRetry_.stop();
    backgroundTimer_.stop();backgroundSince_=-1;remembered_.invalidate();
    silentRestoreAttempted_=false;
    storageStatus_.clear();
    if(offlineJob_)endOffline(QString(),false,false);
    if(folderSync_)endFolderSync(QString(),false);
    clearPreviews();
    keepUploadProgress();
    offlineMoveTimer_.stop();
    offline_.lock();
    if(process_)stop(reason);
    else {
        if (sharedTextRam_) {
            sharedPaths_.clear();
            sharedTextRam_.reset();
            sharedUploadMessage_ = reason;
        }
        wipe(pendingLogin_);
        emit clearInput();
        emit changed();
    }
    if(release)remembered_.releaseForBackground();
}
void LiveAccount::resumeForeground(){
    const bool expired=mf::lifecycle::expired(backgroundSince_,QDateTime::currentMSecsSinceEpoch());
    backgroundTimer_.stop();backgroundSince_=-1;
    if(expired){expireBackground(tr("Background session expired."));return;}
    // A foreground event can arrive immediately before MCE's unlock broadcast.
    // Screen/lock broadcasts still terminate any existing session independently.
    remembered_.foregroundChanged();emit changed();
    finishProfileCleanup();
    if(process_&&process_->bytesAvailable()>0)receive(process_);
    else if(!process_&&!screenOff_&&!touchLocked_)restoreSilently();
    restoreSyncView();
    if (accountDetailsPending_) accountDetailsTimer_.start(150);
}
void LiveAccount::submitPendingLogin(){
    if(pendingLogin_.isEmpty())return;
    const bool readyForResume=unattendedAuthorized_&&phase_==Ready&&expected_==None&&
        pendingLogin_.startsWith("RESUME ");
    if(!ready()&&!readyForResume){wipe(pendingLogin_);stop(tr("Sign-in interrupted."));return;}
    if(!accessAction_.isEmpty()){
        send(pendingLogin_,AccountAccessReply,120000);
        return;
    }
    if (reconnectClock_.isValid() && restoringSaved_)
        traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_WORKER_START_MS %1")
            .arg(reconnectClock_.elapsed()-reconnectWorkerAt_));
    // For interactive reconnect, the worker will start a separate deadline once signed in.
    const int timeout = restoringSaved_ ? (backgroundSyncMode() ? 100000 : 35000) : 85000;
    submitted_=true;emit clearInput();send(pendingLogin_,LoginReply,timeout);
}
