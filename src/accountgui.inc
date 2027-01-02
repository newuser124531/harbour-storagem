// Account information and explicitly remembered sessions; included by liveaccount.cpp.
namespace {
QString readableDeviceFile(const QString& value);
QString storageSize(quint64 bytes){
    const char* units[]={"B","KiB","MiB","GiB","TiB","PiB","EiB"};double amount=double(bytes);int unit=0;
    while(amount>=1024&&unit<6){amount/=1024;++unit;}
    return QStringLiteral("%1 %2").arg(QLocale().toString(amount,'f',unit?1:0),QString::fromLatin1(units[unit]));
}
QString planName(quint64 plan){
    switch(plan){case 0:return QObject::tr("Free");case 1:return QObject::tr("Pro I");case 2:return QObject::tr("Pro II");case 3:return QObject::tr("Pro III");case 4:return QObject::tr("Lite");case 11:return QObject::tr("Starter");case 12:return QObject::tr("Basic");case 13:return QObject::tr("Essential");case 100:return QObject::tr("Business");case 101:return QObject::tr("Pro Flexi");default:return QObject::tr("Plan %1").arg(plan);}
}
}
void LiveAccount::requestAccount(AccountQuery query){
    if((!active()&&!unattendedAuthorized_)||busy())return;
    accountQuery_ = query;
    QByteArray command(query == AccountQuery::Details ? "ACCOUNT\n" : "ACCOUNT-IDENTITY\n");
    send(command, AccountReply, 15000);
}

void LiveAccount::refreshAccount()
{
    if (backgroundSyncMode() || !active() || !initialFolderOpened_) return;
    accountDetailsPending_ = true;
    accountDetailsTimer_.start(150);
}

void LiveAccount::pollAccountDetails()
{
    if (!accountDetailsPending_ || !active() || screenOff_ || touchLocked_) return;
    if (busy()) {
        accountDetailsTimer_.start(300);
        return;
    }
    requestAccount(AccountQuery::Details);
}
void LiveAccount::fetchAccountSessions()
{
    if(!active()||busy()||screenOff_||touchLocked_)return;
    accountSessions_.clear();
    cloudAction_=QStringLiteral("SESSIONS");
    status_=tr("Loading MEGA sessions…");
    QByteArray frame("SESSIONS\n");
    send(frame,CloudReply,30000);
}

void LiveAccount::revokeAccountSession(const QString& session)
{
    if(!active()||busy()||screenOff_||touchLocked_||!mf::drive::id(session.toStdString()))return;
    for(const auto& item:accountSessions_){
        const auto row=item.toMap();
        if(row.value("id").toString()!=session||row.value("current").toBool())continue;
        cloudAction_=QStringLiteral("KILL-SESSION");
        status_=tr("Signing out the selected MEGA session…");
        QByteArray frame="KILL-SESSION "+session.toLatin1()+'\n';
        send(frame,CloudReply,60000);
        return;
    }
}

void LiveAccount::remember(){
    if(!canRemember())return;
    silentRestoreAttempted_=true;
    storageStatus_.clear();
    QByteArray command("SESSION\n");send(command,SessionReply,35000);
}
void LiveAccount::selectAccount(const QString& profile)
{
    if(!foreground()||screenOff_||touchLocked_||busy()||storageBusy()||!remembered_.canSelect(profile))return;
    if(sessionActive()&&usingSavedSession_&&profile==remembered_.profile())return;
    if(!sessionActive()){
        if(!idle())stop(tr("Changing MEGA account."),false,true);
        finishAccountSwitch(profile);
        return;
    }
    switchingAccount_=true;
    nextAccount_=profile;
    silentRestoreAttempted_=true;
    revokingForSwitch_=!usingSavedSession_;
    QByteArray frame=revokingForSwitch_?"REVOKE\n":"SUSPEND\n";
    status_=tr("Switching MEGA account…");
    send(frame,SwitchReply,35000);
}

void LiveAccount::finishAccountSwitch(const QString& profile)
{
    clearRememberedTree();
    savedDownloadRetry_.clear();
    queueReconnectAccount_.clear();
    folderCopyReconnectAttempted_=queueReconnectAttempted_=false;
    offline_.lock();
    storageStatus_.clear();
    if(!foreground()||screenOff_||touchLocked_||!remembered_.select(profile))return;
    silentRestoreAttempted_=false;
    status_.clear();
    emit accountSelectionChanged();
    if(!profile.isEmpty())restoreSaved(true);
    else emit changed();
}

void LiveAccount::renameSavedAccount(const QString& profile,const QString& label)
{
    if(!foreground()||screenOff_||touchLocked_||busy())return;
    if(!remembered_.setLabel(profile,label))append(tr("Could not save this account label."));
}

QString LiveAccount::unattendedProfile() const
{
    if (!remembered_.backgroundEnabled()) return {};
    const auto profile = remembered_.profile();
#ifdef STORAGEM_STORE
    if (!closedSync::enabled(profile)) return {};
#endif
    return profile;
}

void LiveAccount::releaseForClosedSync()
{
    // The hidden activation window opened the journal before D-Bus dispatch.
    // Give the worker the same lease as the existing standalone sync process.
    if (storeBuild()) remembered_.releaseForBackground();
}

void LiveAccount::setUnattendedSync(bool enabled)
{
    if(!foreground()||screenOff_||touchLocked_||busy())return;
    if(enabled&&(!active()||!usingSavedSession_||!offlineReady()||offline_.syncRules().isEmpty())){
        append(tr("Open a saved account with a sync pair before enabling unattended sync."));
        emit changed();
        return;
    }
#ifdef STORAGEM_STORE
    const auto profile = remembered_.profile();
    if (enabled && !closedSync::schedule(profile, closedSyncInterval())) {
        append(tr("Could not update unattended sync for this account."));
        emit changed();
        return;
    }
    if (!enabled && closedSync::enabled(profile)) closedSync::disable();
#endif
    if(!remembered_.setBackgroundEnabled(enabled))append(tr("Could not update unattended sync for this account."));
    else if(enabled&&!prefs_.automaticSync())prefs_.setAutomaticSync(true);
#ifdef STORAGEM_STORE
    if (enabled && !remembered_.backgroundEnabled()) closedSync::disable();
    emit changed();
#endif
}

void LiveAccount::restoreSaved(){restoreSaved(true);}
void LiveAccount::restoreSilently(){restoreSaved(false);}
void LiveAccount::cancelSavedUnlock()
{
    if (!unlockingSavedSignIn()) return;
    silentRestoreAttempted_ = true;
    if (restoringSaved_) {
        remembered_.invalidate();
        offline_.lock();
        stop(tr("Reconnect cancelled. You can retry or sign in with your password."), false, true);
    } else {
        clearRememberedTree();
        remembered_.invalidate();
        finishReconnect(false);
    }
}
void LiveAccount::restoreSaved(bool interactive){
    if(backgroundSyncMode()||!foreground()||screenOff_||touchLocked_)return;
    if(!remembered_.reacquire()){
        if(remembered_.waitingForJournal())journalRetry_.start(1000);
        return;
    }
    if (!canRestoreSaved() || (!interactive && silentRestoreAttempted_)) return;
    clearRememberedTree();
    silentRestoreAttempted_=true;
    storageStatus_.clear();
    if (!protectSavedMemory()) return;
    nodeCacheRestored_ = false;
    wipe(nodeCacheContext_);
    nodeCacheAccount_.clear();
    startReconnectTrace();
    remembered_.restore(interactive);
}

bool LiveAccount::protectSavedMemory()
{
    rlimit core{0,0};
    if(setrlimit(RLIMIT_CORE,&core)||prctl(PR_SET_DUMPABLE,0,0,0,0)){
        storageStatus_=tr("Cannot protect memory before unlocking saved sign-in.");
        append(storageStatus_);
        return false;
    }
    return true;
}

bool LiveAccount::canUnlockOfflineStorage() const
{
    if (!foreground() || screenOff_ || touchLocked_ || storageBusy()) return false;
    if (offline_.ready()) return sessionActive() && accountIdentity_.isEmpty() && !busy();
    return remembered_.canUnlockVault();
}

QString LiveAccount::offlineStorageMessage() const
{
    if (offlineMoveTimer_.isActive()) return tr("Moving encrypted offline storage…");
    if (offline_.missingStorage()) return tr("Reconnect the memory card or restore the offline storage folder.");
    if (offlineReady()) return tr("Encrypted copies are stored on this device.");
    if (remembered_.busy() && !remembered_.message().isEmpty()) return remembered_.message();
    if (!secureStorageAvailable()) {
        const auto message = storageMessage();
        return message.isEmpty() ? tr("Sailfish secure storage is unavailable.") : message;
    }
    if (!hasSavedSession()) return tr("Set up Remember sign-in to use encrypted offline copies.");
    if (offline_.ready() && sessionActive()) {
        if (!accountIdentity_.isEmpty()) return tr("Encrypted copies belong to a different MEGA account.");
        if (expected_ == AccountReply) return tr("Checking which MEGA account is signed in…");
        return tr("The vault is open. Verify the signed-in MEGA account to access its copies.");
    }
    const auto message = storageStatus_.isEmpty() ? remembered_.message() : storageStatus_;
    return message.isEmpty() ? tr("Unlock the saved vault with Sailfish device authentication.") : message;
}

void LiveAccount::unlockOfflineStorage()
{
    if (!canUnlockOfflineStorage()) return;
    if (offline_.ready()) {
        requestAccount(AccountQuery::VerifyIdentity);
        return;
    }
    silentRestoreAttempted_ = true;
    storageStatus_.clear();
    if (protectSavedMemory()) {
        storageDiagnostic(QStringLiteral("DRIVEFISH_OFFLINE_UNLOCK_REQUEST"));
        remembered_.restore(true,true);
    }
}

void LiveAccount::storageDiagnostic(const QString& marker)
{
    if (!backgroundSyncMode()) {
        qWarning("Newuser Storage M %s",qPrintable(marker));
        const auto timestamp = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        storageLog_.append(timestamp + QLatin1Char(' ') + marker);
        if (reconnectClock_.isValid() && marker == QStringLiteral("DRIVEFISH_SECRETS_READ_OK")) {
            reconnectSecretsMs_ = reconnectClock_.elapsed();
            traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_SECRETS_MS %1").arg(reconnectSecretsMs_));
        }
        if (reconnectClock_.isValid() && (marker.startsWith(QStringLiteral("DRIVEFISH_SECRETS_READ_FAILED")) ||
                                         marker == QStringLiteral("DRIVEFISH_SECRETS_READ_TIMEOUT"))) {
            traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_SECRETS_FAILED_MS %1").arg(reconnectClock_.elapsed()));
            finishReconnect(false);
        }
        while (storageLog_.size() > 30) storageLog_.removeFirst();
    }
    append(marker,false);
}

QVariantMap LiveAccount::aboutInfo() const
{
    QFile build(QStringLiteral("/usr/share/harbour-storagem/build-version"));
    const QString package = build.open(QIODevice::ReadOnly) ? QString::fromLatin1(build.read(96)).trimmed() : QString();
    QFile provenance(QStringLiteral("/usr/share/harbour-storagem/sdk-provenance.json"));
    const auto sdkVersion = provenance.open(QIODevice::ReadOnly) ?
        QJsonDocument::fromJson(provenance.read(65536)).object().value(QStringLiteral("sdk_version")).toString() : QString();
    return {{QStringLiteral("packageVersion"),package},
            {QStringLiteral("sdkVersion"),sdkVersion},
            {QStringLiteral("system"),QSysInfo::prettyProductName()},
            {QStringLiteral("architecture"),QSysInfo::buildCpuArchitecture()},
            {QStringLiteral("qt"),QString::fromLatin1(qVersion())}};
}

bool LiveAccount::copySupportReport() const
{
    auto* clipboard = QGuiApplication::clipboard();
    if (!clipboard) return false;

    const auto info = aboutInfo();
    const auto version = QCoreApplication::applicationVersion();
    const auto package = info.value(QStringLiteral("packageVersion")).toString();
    const auto system = info.value(QStringLiteral("system")).toString();
    const auto architecture = info.value(QStringLiteral("architecture")).toString();
    const auto qt = info.value(QStringLiteral("qt")).toString();
    const auto sdk = info.value(QStringLiteral("sdkVersion")).toString();
    QStringList report{
        QStringLiteral("Newuser Storage M %1").arg(version),
        QStringLiteral("Package: %1").arg(package.isEmpty() ? QStringLiteral("harbour-storagem %1").arg(version) : package),
        QStringLiteral("MEGA SDK: %1").arg(sdk.isEmpty() ? QStringLiteral("unknown") : sdk),
        QStringLiteral("System: %1 | Architecture: %2 | Qt: %3").arg(system,architecture,qt),
        QStringLiteral("Captured: %1").arg(QDateTime::currentDateTimeUtc().toString(Qt::ISODate))
    };
    timespec uptime{};
    if (clock_gettime(CLOCK_BOOTTIME,&uptime) == 0)
        report.append(QStringLiteral("Device uptime: %1 s").arg(qlonglong(uptime.tv_sec)));
    report.append(QStringLiteral("Display state: %1 | Touch lock: %2")
        .arg(!displayKnown_ ? QStringLiteral("unknown") : screenOff_ ? QStringLiteral("off") : QStringLiteral("on"),
             !lockKnown_ ? QStringLiteral("unknown") : touchLocked_ ? QStringLiteral("locked") : QStringLiteral("unlocked")));
    report.append(remembered_.diagnosticState());
    report.append(QStringLiteral("Recent secure storage events (this app run, UTC):"));
    if (storageLog_.isEmpty()) report.append(QStringLiteral("No secure storage events recorded."));
    else report += storageLog_;
    clipboard->setText(report.join(QLatin1Char('\n')));
    return true;
}

void LiveAccount::openSavedVault(const QString& slot,const QByteArray& key)
{
    if ((!foreground()&&!unattendedAuthorized_) || screenOff_ || touchLocked_) {
        storageStatus_ = tr("Unlock interrupted. Keep Newuser Storage M open and the display unlocked.");
        storageDiagnostic(QStringLiteral("DRIVEFISH_VAULT_OPEN_INTERRUPTED"));
        return;
    }
    if (!offline_.unlock(slot,key)) {
        storageStatus_ = offline_.missingStorage() ? tr("Reconnect the memory card or restore the offline storage folder.") :
            tr("The saved key could not open the offline vault. Your encrypted files were preserved.");
        storageDiagnostic(QStringLiteral("DRIVEFISH_VAULT_OPEN_FAILED"));
        return;
    }
    storageStatus_ = tr("Encrypted offline storage unlocked.");
    if (active() && offlineReady()) restoreUploadBatch();
    storageDiagnostic(QStringLiteral("DRIVEFISH_VAULT_OPEN_OK"));
}
void LiveAccount::forgetSaved(){
    if(!canForgetSaved())return;
    clearRememberedTree();
    offline_.lock();
    OfflineVault::discardNodeCache(remembered_.profile());
    storageStatus_.clear();
    remembered_.erase();
}
void LiveAccount::cleanUpSavedProfile(const QString& profile, bool deleteCopies)
{
    if (storeBuild() || !canCleanUpSavedProfile() || profile != remembered_.profile()) return;

    cleanupProfile_ = profile;
    cleanupCopies_ = deleteCopies;
    profileCleanup_ = new DeviceCodeRequest(this);
    connect(profileCleanup_, &DeviceCodeRequest::diagnostic, this, &LiveAccount::storageDiagnostic);
    connect(profileCleanup_, &DeviceCodeRequest::finished, this, [this](bool verified) {
        if (!verified) {
            cancelProfileCleanup();
            append(tr("Device security code was not verified."));
            return;
        }
        cleanupVerified_ = true;
        // The system prompt can briefly take the app out of the foreground.
        profileCleanupResumeDeadline_.start(10000);
        finishProfileCleanup();
    });
    status_.clear();
    emit changed();
    if (profileCleanup_) profileCleanup_->start(tr("Remove saved sign-in"));
}

void LiveAccount::cleanUpWithAppPasscode(const QString& profile, bool deleteCopies, const QString& passcode)
{
    if (!storeBuild() || !canCleanUpSavedProfile() || profile != remembered_.profile() || !protectSavedMemory()) return;
    if (!verifyAppPasscode(passcode)) {
        append(appPasscodeMessage_);
        return;
    }
    cleanupProfile_ = profile;
    cleanupCopies_ = deleteCopies;
    cleanupVerified_ = true;
    finishProfileCleanup();
}

void LiveAccount::cancelProfileCleanup()
{
    if (profileCleanup_) {
        profileCleanup_->cancel();
        profileCleanup_->deleteLater();
        profileCleanup_ = nullptr;
    }
    profileCleanupResumeDeadline_.stop();
    cleanupProfile_.clear();
    cleanupCopies_ = cleanupVerified_ = false;
}

void LiveAccount::finishProfileCleanup()
{
    if (!cleanupVerified_ || (!profileCleanup_ && !storeBuild()) || !foreground()) return;
    const auto profile = cleanupProfile_;
    const bool deleteCopies = cleanupCopies_;
    cancelProfileCleanup();
    // Recheck the selection and screen lock after the system prompt returns.
    if (!canCleanUpSavedProfile() || profile != remembered_.profile()) {
        append(tr("Profile cleanup interrupted."));
        return;
    }
    status_.clear();
    if (deleteCopies && !OfflineVault::purgeProfileCopies(profile, true)) {
        append(tr("Reconnect the memory card or restore the offline storage folder."));
        return;
    }
    offline_.lock();
    storageStatus_.clear();
    OfflineVault::discardNodeCache(profile);
    std::function<bool()> removeCopies;
    if (deleteCopies) removeCopies = [profile] { return OfflineVault::purgeProfileCopies(profile); };
    remembered_.erase(true, removeCopies);
}

void LiveAccount::resumeRemembered(const QByteArray& token)
{
    if ((!foreground()&&!unattendedAuthorized_) || screenOff_ || touchLocked_) return;
    if (!idle()) return;
    if (!mf::account::token(token.constData(),std::size_t(token.size()))) {
        clearRememberedTree();
        storageStatus_ = tr("The saved MEGA session is invalid. Choose Sign in with password.");
        emit changed();
        return;
    }

    rememberAfterLogin_ = false;
    restoringSaved_ = true;
    storageStatus_ = tr("Connecting to MEGA with the saved sign-in…");
    if (reconnectClock_.isValid())
        traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_VAULT_AND_CONTINUATION_MS %1")
            .arg(reconnectClock_.elapsed()-reconnectSecretsMs_));
    const bool vaultMatches = (!backgroundSyncMode() || storeBuild()) &&
        offline_.ready() && offline_.slot_ == remembered_.profile();
    const bool matchingHandoff = vaultMatches && !bypassNodeCache_ && !rememberedTreeAccount_.isEmpty() &&
        (offline_.account().isEmpty() || offline_.account() == rememberedTreeAccount_) &&
        rememberedTreeToken_ == QCryptographicHash::hash(token, QCryptographicHash::Sha256);
    auto tree = matchingHandoff ? std::move(rememberedTree_) : std::unique_ptr<QTemporaryDir>();
    const auto cacheAccount = matchingHandoff ? rememberedTreeAccount_ : offline_.account();
    clearRememberedTree();
    if (vaultMatches && !cacheAccount.isEmpty()) {
        // Bind the encrypted snapshot to the profile, account, and saved session.
        QCryptographicHash context(QCryptographicHash::Sha256);
        context.addData(QByteArrayLiteral("storagem-node-cache-v1:"));
        context.addData(offline_.slot_.toLatin1());
        context.addData(cacheAccount.toLatin1());
        context.addData(token);
        nodeCacheContext_ = context.result();
        nodeCacheAccount_ = cacheAccount;
    }
    QByteArray hex=token.toHex();
    pendingLogin_ = backgroundSyncMode() ? "RESUME " :
        reconnectClock_.isValid() ? mf::account::timedResumeCommand : mf::account::foregroundResume;
    pendingLogin_.append(hex).append('\n');
    wipe(hex);
    emit clearInput();
    armWithTree(std::move(tree));
    if (!process_) {
        wipe(pendingLogin_);
        restoringSaved_ = false;
        finishReconnect(false);
        wipe(nodeCacheContext_);
        nodeCacheAccount_.clear();
        nodeCacheRestored_ = false;
        storageStatus_ = status_;
        emit changed();
    }
}
bool LiveAccount::handleAccountReply(bool exited){
    if(expected_==SwitchReply){
        const QByteArray complete=revokingForSwitch_?"REVOKED\n":"SUSPENDED\n";
        const QByteArray failure=revokingForSwitch_?"REVOKE-FAILED\n":"SUSPEND-FAILED\n";
        if(output_==failure||(!complete.startsWith(output_)&&!failure.startsWith(output_))||
           (exited&&output_!=complete)){
            stop(tr("The previous MEGA session could not be closed cleanly."));
            return true;
        }
        if(!exited)return true;
        const auto profile=nextAccount_;
        const bool revoked=revokingForSwitch_;
        stop(tr("MEGA account closed on this device."),revoked,!revoked);
        finishAccountSwitch(profile);
        return true;
    }
    if (expected_ == AccountReply) {
        const auto query = accountQuery_;
        const bool details = query == AccountQuery::Details;
        const QByteArray prefix(details ? "ACCOUNT|" : "ACCOUNT-ID|");
        const QByteArray error("ACCOUNT-ERROR\n"), pending("ACCOUNT-PENDING\n");
        const bool partial = prefix.startsWith(output_) || output_.startsWith(prefix);
        if (exited || output_.size() > int(mf::account::maxDetailsFrame) ||
            (!partial && !error.startsWith(output_) && (!details || !pending.startsWith(output_)))) {
            stop(tr("Invalid account details reply."));
            return true;
        }
        if (!output_.endsWith('\n')) return true;
        const auto reply = output_.toStdString();
        expected_ = None;
        deadline_.stop();
        wipe(output_);
        if (details) {
            if (reply == pending.constData()) {
                accountDetailsTimer_.start(300);
                emit changed();
                return true;
            }
            accountDetailsPending_ = false;
            mf::account::Details info;
            if (!mf::account::decode(reply, info) ||
                (!accountIdentity_.isEmpty() && accountIdentity_ != QString::fromStdString(info.identity))) {
                append(tr("Account details unavailable."), false);
                return true;
            }
            QVariantMap map;
            map.insert(QStringLiteral("email"),displayName(info.email));map.insert(QStringLiteral("plan"),planName(info.plan));
            map.insert(QStringLiteral("capacity"),QVariant::fromValue(qulonglong(info.capacity)));
            map.insert(QStringLiteral("ratio"),info.capacity?double(info.used)/double(info.capacity):0.0);
            map.insert(QStringLiteral("storage"),info.capacity?tr("%1 of %2 used").arg(storageSize(info.used),storageSize(info.capacity)):tr("%1 used · quota unavailable").arg(storageSize(info.used)));
            map.insert(QStringLiteral("transfer"),info.transferCapacity?tr("Transfer quota: %1 of %2").arg(storageSize(info.transferUsed),storageSize(info.transferCapacity)):tr("Transfer quota: %1 used").arg(storageSize(info.transferUsed)));
            map.insert(QStringLiteral("rubbish"),storageSize(info.rubbish));accountInfo_=map;
            QVariantList subscriptions;
            for(const auto& item:info.subscriptions){
                const auto cycle=QString::fromStdString(item.cycle);
                const auto status=item.status==1?tr("Automatic renewal"):item.status==2?tr("Payment method needs attention"):tr("Inactive");
                subscriptions.append(QVariantMap{
                    {"plan",planName(item.plan)},{"status",status},{"trial",item.trial},
                    {"cycle",cycle=="1 M"?tr("Monthly"):cycle=="1 Y"?tr("Yearly"):displayName(item.cycle)},
                    {"renewal",item.renewal?QLocale().toString(QDateTime::fromMSecsSinceEpoch(qint64(item.renewal)*1000).date(),QLocale::ShortFormat):QString()},
                    {"method",displayName(item.method)},{"store",item.gateway==2?QStringLiteral("apple"):item.gateway==3?QStringLiteral("google"):QString()}
                });
            }
            accountInfo_.insert(QStringLiteral("subscriptions"),subscriptions);
            if(info.expiration)
                accountInfo_.insert(QStringLiteral("expiration"),QLocale().toString(QDateTime::fromMSecsSinceEpoch(qint64(info.expiration)*1000).date(),QLocale::ShortFormat));
            append(QStringLiteral("DRIVEFISH_ACCOUNT_DETAILS_RECEIVED"), false);
            return true;
        }
        if (reply != error.constData()) {
            std::string identity;
            if (!mf::account::decodeIdentity(reply, identity)) {
                stop(tr("Invalid account identity."));
                return true;
            }
            accountIdentity_ = QString::fromStdString(identity);
        }
        if (nodeCacheRestored_ && !nodeCacheAccount_.isEmpty() && accountIdentity_ != nodeCacheAccount_) {
            stop(tr("The verified account does not match the cached file tree."), false, true);
            return true;
        }
        if(!backgroundSyncMode()&&usingSavedSession_&&offline_.ready()&&!accountIdentity_.isEmpty()&&
           offline_.accepts(accountIdentity_)&&!offline_.bind(accountIdentity_)){
            offline_.lock();
            storageStatus_=tr("Could not bind offline storage to this account.");
        }
        if (query == AccountQuery::VerifyIdentity) {
            if (accountIdentity_.isEmpty()) append(tr("Account details unavailable."), false);
            else {
                restoreUploadBatch();
                emit changed();
            }
            return true;
        }
        if (rememberAfterLogin_) {
            rememberAfterLogin_ = false;
            // Check the authenticated identity before touching an existing offline key.
            if (!accountIdentity_.isEmpty() && canRememberOnSignIn() && canRemember()) {
                remember();
                return true;
            }
            storageStatus_ = sharedPaths_.isEmpty()
                ? tr("Could not save this sign-in.")
                : tr("Finish the shared upload before saving this sign-in.");
        }
        if (!backgroundSyncMode()&&!accountIdentity_.isEmpty()) restoreUploadBatch();
        if (!backgroundSyncMode()&&prefs_.automaticSync()&&!accountIdentity_.isEmpty())remoteSyncTimer_.start();
        if (offline_.ready() && !accountIdentity_.isEmpty() && !offline_.accepts(accountIdentity_))
            storageStatus_ = tr("Encrypted offline files belong to a different MEGA account.");
        reconnectRootPending_ = usingSavedSession_ && !backgroundSyncMode();
        if (reconnectRootPending_ && reconnectClock_.isValid() && reconnectAccountAt_ >= 0) {
            reconnectFolderAt_ = reconnectClock_.elapsed();
            traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_ACCOUNT_CHECK_MS %1")
                .arg(reconnectFolderAt_-reconnectAccountAt_));
        }
        if (reconnectRootPending_) watchReconnectCatchUp();
        if(backgroundSyncMode()){
            unattendedReady_=!accountIdentity_.isEmpty()&&offline_.account()==accountIdentity_;
            if(unattendedReady_)advanceUnattended();
            else finishUnattended(false);
        }else root();
        return true;
    }
    if(expected_!=SessionReply)return false;
    const QByteArray header("SESSION "),error("SESSION-ERROR\n");
    if(output_.size()>int(2*mf::account::maxToken+9)||(!header.startsWith(output_)&&!output_.startsWith(header)&&!error.startsWith(output_))){stop(tr("Invalid session export reply."));return true;}
    if(output_==error){stop(tr("Could not suspend the remote session locally."));return true;}
    // Do not store credentials unless the native worker acknowledged local logout
    // and exited successfully. The finished callback passes exited=true only then.
    if(!exited)return true;
    if(!foreground()||!output_.startsWith(header)||!output_.endsWith('\n')||output_.size()<11||(output_.size()-9)%2){stop(tr("Session save interrupted or invalid."));return true;}
    QByteArray hex=output_.mid(8,output_.size()-9);
    for(const auto c:hex){if(mf::drive::digit(c)<0){wipe(hex);stop(tr("Invalid session export encoding."));return true;}}
    QByteArray token=QByteArray::fromHex(hex);wipe(hex);
    if(!mf::account::token(token.constData(),std::size_t(token.size()))){wipe(token);stop(tr("Invalid exported session credential."));return true;}
    const bool refreshSaved = remembered_.hasRecord();
    const auto handoffAccount = accountIdentity_;
    auto handoffTree = !handoffAccount.isEmpty() && cache_ ? mf::ram::stageNodeCache(cache_->path())
                                                         : std::unique_ptr<QTemporaryDir>();
    stop(tr("Session suspended locally. Saving protected sign-in…"),false,true);
    if (!handoffAccount.isEmpty()) {
        rememberedTree_ = std::move(handoffTree);
        rememberedTreeAccount_ = handoffAccount;
        rememberedTreeToken_ = QCryptographicHash::hash(token, QCryptographicHash::Sha256);
        rememberedTreeTimer_.start(120000);
    }
    if (refreshSaved) remembered_.refresh(token,offline_.key_);
    else remembered_.save(token);
    wipe(token);
    return true;
}
QVariantList LiveAccount::transferHistory() const
{
    if (!active()) return {};
    auto history = transferHistory_;
    if (!offlineReady() || !offline_.accepts(accountIdentity_)) return history;
    QSet<QString> seen;
    for (const auto& value : history) seen.insert(value.toMap().value("id").toString());
    for (const auto& value : offline_.transferHistory()) {
        if (history.size() >= OfflineVault::historyLimit) break;
        const auto id = value.toObject().value("id").toString();
        if (!id.isEmpty() && !seen.contains(id)) {
            history.append(value.toVariant());
            seen.insert(id);
        }
    }
    return history;
}

void LiveAccount::clearTransferHistory()
{
    if (!active() || busy()) return;
    if (offlineReady() && offline_.accepts(accountIdentity_) &&
        !offline_.setTransfers(accountIdentity_,offline_.transferQueue(),QJsonArray())) {
        append(tr("Could not clear protected transfer history."));
        return;
    }
    transferHistory_.clear();
    emit changed();
}

bool LiveAccount::recordTransfer(bool download,bool success,const QString& result,const QJsonArray* jobs){
    if(transferName_.isEmpty())return false;
    QVariantMap row;row.insert(QStringLiteral("kind"),download?QStringLiteral("download"):QStringLiteral("upload"));
    row.insert(QStringLiteral("name"),transferName_);row.insert(QStringLiteral("result"),result);
    row.insert(QStringLiteral("success"),success);
    const auto source = success ? readableDeviceFile(transferSource_) : QString();
    row.insert(QStringLiteral("source"),source);
    row.insert(QStringLiteral("openable"),success && (download || !source.isEmpty()));
    row.insert(QStringLiteral("id"),QUuid::createUuid().toString());
    row.insert(QStringLiteral("when"),QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
    transferHistory_.prepend(row);
    while(transferHistory_.size()>OfflineVault::historyLimit)transferHistory_.removeLast();
    const bool canSave=offlineReady()&&offline_.accepts(accountIdentity_);
    const bool saved=canSave?offline_.setTransfers(accountIdentity_,jobs?*jobs:offline_.transferQueue(),
                         QJsonArray::fromVariantList(transferHistory())):jobs==nullptr;
    transferName_.clear();transferSource_.clear();
    if (!queueRunning_ && success)
        postNotification(download ? tr("Download complete") : tr("Upload complete"));
    return saved;
}

bool LiveAccount::openDownload(const QString& name){
    if(!foreground()||!safeName(name))return false;
    const auto directory=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if(directory.isEmpty())return false;
    const QFileInfo file(QDir(directory).filePath(name));
    return file.isFile()&&!file.isSymLink()&&file.isReadable()&&
        QDesktopServices::openUrl(QUrl::fromLocalFile(file.absoluteFilePath()));
}
void LiveAccount::openTransfer(const QString& id){
    if(!active())return;
    for(const auto& transfer:transferHistory()){
        const auto row=transfer.toMap();
        if(row.value(QStringLiteral("id")).toString()!=id)continue;
        if(!row.value(QStringLiteral("success")).toBool() || !row.value(QStringLiteral("openable")).toBool())return;
        const auto source=row.value(QStringLiteral("source")).toString();
        const bool opened=source.isEmpty()?openDownload(row.value(QStringLiteral("name")).toString()):
            readableDeviceFile(source)==source && QDesktopServices::openUrl(QUrl::fromLocalFile(source));
        if(!opened)
            append(tr("The local file is missing or no installed viewer could open it."));
        return;
    }
}
