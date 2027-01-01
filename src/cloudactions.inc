// Cloud actions use the worker's last displayed page to scope each operation.
void LiveAccount::fetchFileVersions(const QString& id, int page)
{
    if (!active() || busy() || !displayed(id) || viewMode_ == "RUBBISH" ||
        page<0 || page>int(mf::drive::maxCount/mf::cloud::versionLimit)) return;
    fileVersions_.clear();
    versionPage_=page;
    moreVersions_=false;
    versionFile_ = id;
    cloudAction_ = QStringLiteral("VERSIONS");
    status_ = tr("Loading version history…");
    QByteArray frame = "VERSIONS " + id.toLatin1() + ' ' + QByteArray::number(page*int(mf::cloud::versionLimit)) + '\n';
    send(frame, CloudReply, 15000);
}

void LiveAccount::changeFileVersion(const QString& id, const QString& version, bool remove)
{
    if (!active() || busy() || id != versionFile_ || !displayed(id)) return;
    bool listed = false;
    for (const auto& row : fileVersions_)
        if (row.toMap().value("id").toString() == version) listed = true;
    if (!listed) return;
    cloudAction_ = remove ? QStringLiteral("DELETE-VERSION") : QStringLiteral("RESTORE-VERSION");
    status_ = remove ? tr("Deleting earlier version…") : tr("Restoring version…");
    QByteArray frame = cloudAction_.toLatin1() + ' ' + id.toLatin1() + ' ' + version.toLatin1() + '\n';
    send(frame, CloudReply, 35000);
}
void LiveAccount::viewFileVersion(const QString& id,const QString& version,bool preview)
{
    if(!active()||busy()||id!=versionFile_||!displayed(id))return;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){append(tr("Connect to Wi-Fi to download this version."));return;}
    QVariantMap selected;
    for(const auto& row:browserEntries_)if(row.toMap().value("id").toString()==id){
        selected=row.toMap();break;
    }
    for(const auto& value:fileVersions_){
        const auto row=value.toMap();
        if(row.value("id").toString()!=version)continue;
        const auto bytes=row.value("bytes").toULongLong();
        const auto original=selected.value("name").toString();
        const bool large=bytes>mf::download::maxBytes;
        if(selected.isEmpty()||!safeName(original)||bytes>mf::download::maxSavedBytes||(preview&&large))return;
        selected.insert("bytes",QVariant::fromValue(bytes));
        selected.insert("canDownload",true);
        if(preview&&!canPreview(selected)){
            append(tr("Use Save earlier version to open this format in another app."));
            return;
        }
        const QFileInfo file(original);
        const auto extension=file.suffix().isEmpty()?QString():QLatin1Char('.')+file.suffix();
        const auto suffix=QStringLiteral(" (%1)").arg(version);
        auto name=file.completeBaseName()+suffix+extension;
        if(!safeName(name))name=QStringLiteral("MEGA version")+suffix+extension;
        const auto directory=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        const bool resume=!preview&&bytes&&prefs_.resumeQueuedDownloads();
        if(!safeName(name))return;
        if(!preview){
            const QFileInfo target(QDir(directory).filePath(name));
            if(target.exists()||target.isSymLink()){
                append(tr("A file with that name already exists in the destination folder."));
                return;
            }
        }
        const bool prepared=resume?prepareResumableDownload(directory,version,name,bytes):
            large?prepareLargeDownload(directory,bytes):prepareProgress(bytes);
        if(!prepared)return;
        previewAfterDownload_=preview;
        openWithAfterDownload_=false;
        previewOwner_=0;
        previewNode_=preview?version:QString();
        downloadName_=preview?original:name;
        downloadFolder_.clear();
        downloadBytes_=bytes;
        transferName_=name;
        transferSource_.clear();
        openAfterDownload_=shareAfterDownload_=false;
        QByteArray frame=resume?"VERSION-RESUME ":large?"VERSION-SAVE-LARGE ":"VERSION-GET ";
        frame+=id.toLatin1()+' '+version.toLatin1()+' '+QByteArray::number(bytes);
        if(resume||large)frame+=' '+QFile::encodeName(resume?resumedDownloadStage_:savedDownloadStage_->path()).toHex();
        frame+='\n';
        send(frame,DownloadReply,(resume||large)?3630000:630000);
        return;
    }
}

void LiveAccount::inviteToFolder(const QString& id, const QString& email, const QString& access)
{
    if (!active() || busy() || !displayed(id) || viewMode_=="RUBBISH" || viewMode_=="INCOMING" ||
        viewMode_=="SHARED" || !mf::cloud::shareAccess(access.toStdString())) return;
    auto address = email.trimmed().toUtf8();
    if (!mf::cloud::shareEmail(address.toStdString())) {
        append(tr("Enter a valid email address."));
        return;
    }
    if (folderAccessId_!=id) {
        folderAccessId_=id;
        folderAccess_.clear();
        folderAccessReady_=false;
    }
    cloudAction_ = QStringLiteral("INVITE");
    QByteArray frame = "INVITE " + id.toLatin1() + ' ' + access.toLatin1() + ' ' + address.toHex() + '\n';
    wipe(address);
    status_ = tr("Sending folder invitation…");
    send(frame, CloudReply, 55000);
}

bool LiveAccount::previewPublicLink(const QString& link,const QString& key,const QString& password)
{
    if(!canMutate())return false;
    auto url=link.trimmed().toUtf8();
    QByteArray credential("-");
    if(mf::sharing::protectedLink(url.toStdString())){
        auto secret=password.toUtf8();
        if(!valid(secret,256)){
            wipe(secret);
            wipe(url);
            append(tr("Enter the password for this MEGA link."));
            return false;
        }
        credential=secret.toHex();
        wipe(secret);
    }else{
        if(!key.trimmed().isEmpty()&&!url.contains('#'))url.append('#').append(key.trimmed().toUtf8());
        const auto canonical=mf::sharing::canonicalPublicLink(url.toStdString());
        if(canonical.empty()){
            wipe(url);
            append(tr("Enter a public MEGA link with its key."));
            return false;
        }
        url=QByteArray::fromStdString(canonical);
    }
    publicDestination_=id_;
    publicPreview_.clear();
    requestedPublicFolder_.clear();
    requestedPublicOffset_=0;
    cloudAction_=QStringLiteral("PUBLIC-OPEN");
    status_=tr("Opening public link…");
    QByteArray frame="PUBLIC-OPEN "+id_.toLatin1()+' '+url.toHex()+' '+credential+'\n';
    wipe(url);
    wipe(credential);
    send(frame,CloudReply,95000);
    return expected_==CloudReply;
}

void LiveAccount::browsePublicPreview(const QString& folder,int offset)
{
    if(!canMutate()||id_!=publicDestination_||publicPreview_.isEmpty()||
       !mf::drive::id(folder.toStdString())||offset<0||
       offset%int(mf::drive::pageSize)||offset>int(mf::drive::maxCount))return;
    requestedPublicFolder_=folder;
    requestedPublicOffset_=offset;
    cloudAction_=QStringLiteral("PUBLIC-PAGE");
    status_=tr("Loading public folder…");
    QByteArray frame="PUBLIC-PAGE "+folder.toLatin1()+' '+QByteArray::number(offset)+'\n';
    send(frame,CloudReply,30000);
}

void LiveAccount::importPublicPreview(const QString& selection)
{
    if(!canMutate()||id_!=publicDestination_||publicPreview_.isEmpty())return;
    QByteArray frame="PUBLIC-IMPORT "+id_.toLatin1();
    if(!selection.isEmpty()){
        if(!publicPreview_.value("folder").toBool()||!mf::drive::id(selection.toStdString()))return;
        frame+=' '+selection.toLatin1();
    }
    cloudAction_=QStringLiteral("PUBLIC-IMPORT");
    status_=selection.isEmpty()?tr("Importing public link…"):tr("Importing selected public item…");
    frame+='\n';
    send(frame,CloudReply,180000);
}

void LiveAccount::fetchFolderAccess(const QString& id, int page)
{
    if (!active() || busy() || viewMode_=="RUBBISH" || viewMode_=="INCOMING" || viewMode_=="SHARED" ||
        !displayed(id) || !mf::drive::id(id.toStdString()) ||
        page<0 || page>int(mf::drive::maxCount/mf::cloud::memberLimit)) return;
    folderAccessId_=id;
    accessPage_=page;
    moreAccessMembers_=false;
    folderAccess_.clear();
    folderAccessReady_=false;
    cloudAction_=QStringLiteral("FOLDER-ACCESS");
    status_=tr("Loading folder access…");
    QByteArray frame="FOLDER-ACCESS "+id.toLatin1()+' '+QByteArray::number(page*int(mf::cloud::memberLimit))+'\n';
    send(frame,CloudReply,15000);
}

void LiveAccount::setFolderAccess(const QString& id,const QString& email,const QString& access)
{
    if (!active() || busy() || !folderAccessReady_ || id!=folderAccessId_ || !displayed(id) ||
        !mf::cloud::shareEmail(email.toStdString()) ||
        (access!="REMOVE" && !mf::cloud::shareAccess(access.toStdString()))) return;
    for (const auto& value:folderAccess_) {
        const auto row=value.toMap();
        if (row.value("email").toString()!=email) continue;
        if (row.value("access").toString()==access) return;
        cloudAction_=QStringLiteral("SET-ACCESS");
        status_=access=="REMOVE"?tr("Removing folder access…"):tr("Updating folder access…");
        QByteArray frame="SET-ACCESS "+id.toLatin1()+' '+access.toLatin1()+' '+email.toUtf8().toHex()+'\n';
        send(frame,CloudReply,55000);
        return;
    }
}

void LiveAccount::pollAccountAlerts()
{
    if(busy()||screenOff_||touchLocked_||accountIdentity_.isEmpty()||
       (!active()&&!(unattendedAuthorized_&&unattendedReady_&&sessionActive())))return;
#ifndef QT_NO_BEARERMANAGEMENT
    if(!backgroundSyncMode()&&!networkConfigurations_.isOnline())return;
#endif
    cloudAction_=QStringLiteral("ACTIVITY-POLL");
    QByteArray frame("ACTIVITY-POLL\n");
    send(frame,CloudReply,15000);
}

void LiveAccount::fetchActivity(const QString& collection,int offset)
{
    if(!active()||busy()||!mf::cloud::activityKind(collection.toStdString())||offset<0||
       offset%int(mf::drive::pageSize)||offset>int(mf::drive::maxCount))return;
    if(collection!=activityKind_)accountActivity_.clear();
    activityKind_=collection;
    activityOffset_=offset;
    cloudAction_=QStringLiteral("ACTIVITY-LIST");
    status_=tr("Loading account activity…");
    QByteArray frame="ACTIVITY-LIST "+collection.toLatin1()+' '+QByteArray::number(offset)+'\n';
    send(frame,CloudReply,15000);
}

void LiveAccount::changeActivity(const QString& action,const QString& value)
{
    if(!active()||busy()||accountActivity_.value("kind").toString()!=activityKind_||
       !mf::cloud::activityAction(activityKind_.toStdString(),action.toStdString()))return;
    QByteArray argument="-";
    if(action=="INVITE"){
        const auto address=value.trimmed().toUtf8();
        if(!mf::cloud::shareEmail(address.toStdString())){
            append(tr("Enter a valid contact email address."));
            return;
        }
        argument=address.toHex();
    }else if(action!="READ"){
        bool shown=false;
        for(const auto& item:accountActivity_.value("items").toList())
            if(item.toMap().value("id").toString()==value)shown=true;
        if(!shown||!mf::drive::id(value.toStdString()))return;
        argument=value.toLatin1();
    }
    cloudAction_=QStringLiteral("ACTIVITY-CHANGE");
    status_=tr("Updating account activity…");
    QByteArray frame="ACTIVITY-CHANGE "+action.toLatin1()+' '+argument+'\n';
    send(frame,CloudReply,35000);
}

void LiveAccount::clearAccountSecurity()
{
    accountTwoFactorSeed_.clear();
    emit changed();
}

void LiveAccount::fetchAccountSecurity()
{
    if (!active() || busy()) return;
    accountTwoFactor_=-1;
    accountTwoFactorSeed_.clear();
    cloudAction_=QStringLiteral("ACCOUNT-SECURITY");
    status_=tr("Loading account security…");
    QByteArray frame("ACCOUNT-SECURITY\n");
    send(frame,CloudReply,35000);
}

void LiveAccount::startTwoFactorSetup()
{
    if (!active() || busy() || accountTwoFactor_!=0 || screenOff_ || touchLocked_) return;
    accountTwoFactorSeed_.clear();
    cloudAction_=QStringLiteral("ACCOUNT-2FA-SETUP");
    status_=tr("Getting authenticator key…");
    QByteArray frame("ACCOUNT-2FA-SETUP\n");
    send(frame,CloudReply,65000);
}

void LiveAccount::setAccountTwoFactor(bool enable,const QString& pin)
{
    if (!active() || busy() || accountTwoFactor_!=(enable?0:1) ||
        (enable&&accountTwoFactorSeed_.isEmpty()) || !mf::cloud::twoFactorPin(pin.toStdString())) return;
    cloudAction_=QStringLiteral("ACCOUNT-2FA-CHANGE");
    status_=tr("Updating two-factor authentication…");
    QByteArray frame=(enable?"ACCOUNT-2FA ON ":"ACCOUNT-2FA OFF ")+pin.toLatin1().toHex()+'\n';
    send(frame,CloudReply,35000);
}

void LiveAccount::changeAccountPassword(const QString& previous,const QString& replacement,const QString& pin)
{
    if (!active() || busy() || accountTwoFactor_<0 || (accountTwoFactor_==1&&!mf::cloud::twoFactorPin(pin.toStdString())))
        return;
    auto oldPassword=previous.toUtf8(),newPassword=replacement.toUtf8();
    if (!valid(oldPassword,1024)||!valid(newPassword,1024)) {
        wipe(oldPassword);wipe(newPassword);
        append(tr("Enter both passwords using at most 1,024 UTF-8 bytes each."));
        return;
    }
    cloudAction_=QStringLiteral("ACCOUNT-PASSWORD");
    status_=tr("Changing MEGA password…");
    QByteArray frame="ACCOUNT-PASSWORD "+oldPassword.toHex()+' '+newPassword.toHex()+' '+
        (accountTwoFactor_==1?pin.toLatin1().toHex():QByteArray("-"))+'\n';
    wipe(oldPassword);wipe(newPassword);
    send(frame,CloudReply,35000);
}

void LiveAccount::fetchMegaPlans()
{
    if(!active()||busy())return;
    megaPlans_.clear();
    cloudAction_=QStringLiteral("MEGA-PLANS");
    status_=tr("Loading MEGA plans…");
    QByteArray frame("MEGA-PLANS\n");
    send(frame,CloudReply,35000);
}

void LiveAccount::fetchDeviceBackups(int page)
{
    if(!active()||busy()||page<0||page>int(mf::drive::maxCount/mf::devices::limit))return;
    deviceBackups_.clear();deviceBackupsMore_=false;deviceBackupPage_=page;
    cloudAction_=QStringLiteral("DEVICE-BACKUPS");
    status_=tr("Loading device backups…");
    QByteArray frame="DEVICE-BACKUPS "+QByteArray::number(page*int(mf::devices::limit))+'\n';
    send(frame,CloudReply,35000);
}

void LiveAccount::changeDeviceBackup(const QString& id,bool pause)
{
    if (!active() || busy() || !mf::drive::id(id.toStdString())) return;
    if (std::none_of(deviceBackups_.cbegin(),deviceBackups_.cend(),[&](const QVariant& row){
        return row.toMap().value("id").toString()==id;
    })) return;
    cloudAction_=QStringLiteral("DEVICE-BACKUP");
    status_=tr("Updating device backup…");
    QByteArray frame="DEVICE-BACKUP "+id.toLatin1()+(pause?" PAUSE\n":" RESUME\n");
    send(frame,CloudReply,65000);
}

void LiveAccount::fetchContactSecurity(const QString& id)
{
    if (!active() || busy() || activityKind_!="CONTACTS" || !mf::drive::id(id.toStdString())) return;
    contactSecurity_.clear();
    contactSecurityId_=id;
    cloudAction_=QStringLiteral("CONTACT-KEY");
    status_=tr("Loading contact fingerprint…");
    QByteArray frame="CONTACT-KEY "+id.toLatin1()+'\n';
    send(frame,CloudReply,35000);
}

void LiveAccount::verifyContactSecurity(const QString& id,const QString& fingerprint)
{
    auto confirmed=fingerprint.simplified().remove(QLatin1Char(' ')).toLower();
    if (!active() || busy() || id!=contactSecurityId_ || activityKind_!="CONTACTS" ||
        contactSecurity_.value("fingerprint").toString()!=confirmed || !mf::cloud::fingerprint(confirmed.toStdString()))
        return;
    cloudAction_=QStringLiteral("CONTACT-VERIFY");
    status_=tr("Verifying contact…");
    QByteArray frame="CONTACT-VERIFY "+id.toLatin1()+' '+confirmed.toLatin1()+'\n';
    send(frame,CloudReply,65000);
}

void LiveAccount::fetchAlbums(int offset)
{
    if(!active()||busy()||offset<0||
       offset%int(mf::drive::pageSize)||offset>int(mf::drive::maxCount))return;
    requestedAlbumOffset_=offset;
    cloudAction_=QStringLiteral("ALBUM-LIST");
    status_=tr("Loading albums…");
    QByteArray frame="ALBUM-LIST "+QByteArray::number(offset)+'\n';
    send(frame,CloudReply,15000);
}

void LiveAccount::changeAlbum(const QString& operation,const QString& id,const QString& value)
{
    if(!active()||busy())return;
    const auto name=value.trimmed();
    QByteArray argument="-";
    if(operation=="CREATE"||operation=="RENAME"){
        if(!safeName(name)||(operation=="RENAME"&&!mf::drive::id(id.toStdString())))return;
        argument=name.toUtf8().toHex();
    }else if(operation=="DELETE"){
        if(!mf::drive::id(id.toStdString()))return;
    }else if(operation=="ADD"||operation=="REMOVE"||operation=="COVER"){
        if(!mf::drive::id(id.toStdString())||!displayed(value))return;
        if(operation=="ADD"){
            if(viewMode_=="RUBBISH"||viewMode_=="INCOMING"||viewMode_=="SHARED")return;
            const auto eligible = std::any_of(browserEntries_.cbegin(),browserEntries_.cend(),[&](const QVariant& row) {
                const auto entry=row.toMap();
                return entry.value("id").toString()==value && canAddToAlbum(entry);
            });
            if (!eligible) return;
        }else if(viewMode_!="ALBUM"||viewTerm_!=id)return;
        argument=value.toLatin1();
    }else return;
    if(operation=="RENAME"||operation=="DELETE"){
        bool listed=false;
        for(const auto& row:albums_)if(row.toMap().value("id").toString()==id)listed=true;
        if(!listed)return;
    }
    cloudAction_=QStringLiteral("ALBUM-")+operation;
    status_=tr("Updating album…");
    QByteArray frame="ALBUM-CHANGE "+operation.toLatin1()+' '+
        (operation=="CREATE"?QByteArray("-"):id.toLatin1())+' '+argument+'\n';
    send(frame,CloudReply,35000);
}

void LiveAccount::changeAlbumItems(const QString& operation,const QString& id,const QStringList& items)
{
    const bool add=operation=="ADD";
    if(!canTrash()||(!add&&(operation!="REMOVE"||viewMode_!="ALBUM"||viewTerm_!=id))||
       !mf::drive::id(id.toStdString())||id.toStdString()==mf::views::virtualId())return;
    const auto entries=selectedBrowserEntries(items);
    if(entries.isEmpty()||entries.size()!=items.size())return;
    QByteArray frame=QByteArray("ALBUM-ITEMS ")+operation.toLatin1()+' '+id.toLatin1();
    QStringList ordered;
    for(const auto& value:entries){
        const auto row=value.toMap();
        const auto item=row.value("id").toString();
        if(!mf::drive::id(item.toStdString())||row.value("directory").toBool()||
           (add&&!canAddToAlbum(row)))return;
        frame.append(' ').append(item.toLatin1());
        ordered.append(item);
    }
    extraManagement(frame,QStringLiteral("ALBUM-")+operation,35000*ordered.size(),ordered);
}

bool LiveAccount::handleCloudReply(bool exited)
{
    if (expected_ != CloudReply) return false;
    const QByteArray ok("CLOUD-OK\n"), refused("CLOUD-REFUSED\n"), failed("CLOUD-FAILED\n");
    const QByteArray end("END\n");
    const bool pollingAlerts=cloudAction_=="ACTIVITY-POLL";
    const bool activityListing=cloudAction_=="ACTIVITY-LIST"||pollingAlerts;
    const bool albumListing=cloudAction_=="ALBUM-LIST";
    const bool publicListing=cloudAction_=="PUBLIC-OPEN"||cloudAction_=="PUBLIC-PAGE";
    const bool securityState=cloudAction_=="ACCOUNT-SECURITY";
    const bool securitySeed=cloudAction_=="ACCOUNT-2FA-SETUP";
    const QByteArray securityPrefix=securityState?"SECURITY-STATE ":"SECURITY-SEED ";
    const bool securityFrame=(securityState||securitySeed) &&
        (securityPrefix.startsWith(output_)||output_.startsWith(securityPrefix));
    const bool deviceListing=cloudAction_=="DEVICE-BACKUPS";
    const bool planListing=cloudAction_=="MEGA-PLANS";
    const bool contactKey=cloudAction_=="CONTACT-KEY";
    const bool sessionListing=cloudAction_=="SESSIONS";
    const bool versionsListing = cloudAction_ == "VERSIONS";
    const bool accessListing = cloudAction_ == "FOLDER-ACCESS";
    const bool nodeDetails = cloudAction_ == "NODE-INFO";
    const QByteArray header=planListing?"MEGA-PLANS\n":deviceListing?"DEVICE-BACKUPS\n":contactKey?"CONTACT-KEY\n":sessionListing?"SESSIONS\n":albumListing||publicListing||activityListing?"DRIVE|":accessListing?"FOLDER-ACCESS\n":nodeDetails?"NODE-INFO\n":"VERSIONS\n";
    const bool listing=planListing||deviceListing||contactKey||sessionListing||versionsListing||accessListing||nodeDetails||albumListing||publicListing||activityListing;
    const bool listFrame=listing && (header.startsWith(output_) || output_.startsWith(header));
    if (exited || output_.size() > (deviceListing||sessionListing||albumListing||publicListing||activityListing?int(mf::drive::maxFrame):accessListing?34000:nodeDetails?14500:7000) || (!listFrame && !securityFrame &&
        !ok.startsWith(output_) && !refused.startsWith(output_) && !failed.startsWith(output_))) {
        stop(tr("Unexpected cloud action reply."));
        return true;
    }
    if (output_ == failed) {
        stop(tr("The cloud change could not be confirmed. Check the destination before retrying."));
        return true;
    }
    if (output_ != refused && output_ != ok && !(listFrame && output_.endsWith(end)) &&
        !(securityFrame && output_.endsWith('\n'))) return true;

    deadline_.stop();
    expected_ = None;
    const auto action = cloudAction_;
    cloudAction_.clear();
    if (output_ == refused) {
        wipe(output_);
        if(planListing){append(tr("MEGA plans are temporarily unavailable."));return true;}
        if(pollingAlerts){
            if(backgroundSyncMode())QTimer::singleShot(0,this,&LiveAccount::advanceUnattended);
            emit changed();return true;
        }
        if(action=="SET-NODE-INFO"){
            nodeInfoUpdateRefused_=true;
            fetchNodeInfo(nodeInfoId_);
            return true;
        }
        if(albumListing){
            if(requestedAlbumOffset_!=0){fetchAlbums(0);return true;}
            albums_.clear();albumOffset_=albumTotal_=0;
        }
        if(activityListing){
            if(activityOffset_!=0){fetchActivity(activityKind_,0);return true;}
            accountActivity_.clear();
        }
        append(activityListing?tr("Account activity is unavailable."):publicListing?tr("The public link or folder could not be opened. Check the key, password, and link expiry."):albumListing?tr("Albums are unavailable."):versionsListing ? tr("Version history is unavailable.") :
               accessListing ? tr("Folder access is unavailable.") :
               nodeDetails ? tr("File details are unavailable.") :
               tr("MEGA refused the operation. Check the item, permissions, and destination."));
        return true;
    }
    if(planListing){
        std::vector<mf::plans::Plan> rows;
        if(!mf::plans::decode(output_.toStdString(),rows)){stop(tr("Invalid MEGA plans reply."));return true;}
        wipe(output_);status_.clear();
        for(const auto& row:rows){
            const auto price=QLocale().toString(double(row.cents)/100,'f',2)+QLatin1Char(' ')+QString::fromStdString(row.currency);
            megaPlans_.append(QVariantMap{{"name",planName(row.level)},{"price",price},
                {"period",tr("%n month(s)",nullptr,int(row.months))},
                {"storage",row.storageGiB?storageSize(row.storageGiB*1024ULL*1024*1024):QString()}});
        }
        emit changed();return true;
    }
    if(securityFrame){
        auto value=output_.mid(securityPrefix.size(),output_.size()-securityPrefix.size()-1);
        wipe(output_);
        if(securityState && (value=="0"||value=="1")){
            accountTwoFactor_=value=="1"?1:0;
        }else if(securitySeed && mf::cloud::twoFactorSeed(value.toStdString()) &&
                 active() && !screenOff_ && !touchLocked_){
            accountTwoFactorSeed_=QString::fromLatin1(value);
        }else{
            wipe(value);
            stop(tr("Invalid account security reply."));
            return true;
        }
        wipe(value);
        status_.clear();
        emit changed();
        return true;
    }
    if(deviceListing){
        std::vector<mf::devices::Backup> rows;
        if(!mf::devices::decode(output_.toStdString(),rows,&deviceBackupsMore_)){
            stop(tr("Invalid device backup list."));
            return true;
        }
        deviceBackups_.clear();
        for(const auto& row:rows){
            const auto time=row.updated?QLocale().toString(
                QDateTime::fromMSecsSinceEpoch(qint64(row.updated)*1000),QLocale::ShortFormat):QString();
            deviceBackups_.append(QVariantMap{{"id",QString::fromStdString(row.id)},{"name",displayName(row.name)},
                {"device",displayName(row.agent)},{"type",int(row.type)},{"state",int(row.state)},{"updated",time}});
        }
        wipe(output_);
        status_.clear();
        emit changed();
        return true;
    }
    if(contactKey){
        const auto lines=output_.split('\n');
        const auto fields=lines.size()==4?lines[1].split('|'):QList<QByteArray>();
        if(lines.size()!=4 || lines[2]!="END" || fields.size()!=2 ||
           !mf::cloud::fingerprint(fields[0].toStdString()) || (fields[1]!="0"&&fields[1]!="1")){
            stop(tr("Invalid contact fingerprint reply."));
            return true;
        }
        contactSecurity_=QVariantMap{{"id",contactSecurityId_},{"fingerprint",QString::fromLatin1(fields[0])},
            {"verified",fields[1]=="1"}};
        wipe(output_);
        status_.clear();
        emit changed();
        return true;
    }
    if(sessionListing){
        std::vector<mf::sessions::Row> rows;
        if(!mf::sessions::decode(output_.toStdString(),rows)){
            stop(tr("Invalid MEGA sessions reply."));
            return true;
        }
        accountSessions_.clear();
        for(const auto& row:rows){
            const auto used=row.used?QLocale().toString(
                QDateTime::fromMSecsSinceEpoch(qint64(row.used)*1000),QLocale::ShortFormat):QString();
            accountSessions_.append(QVariantMap{{"id",QString::fromStdString(row.id)},
                {"agent",displayName(row.agent)},{"country",displayName(row.country)},
                {"used",used},{"current",row.current}});
        }
        wipe(output_);
        status_.clear();
        emit changed();
        return true;
    }
    if(activityListing){
        mf::drive::Page page;
        if(!mf::drive::decode(output_.toStdString(),page)||!mf::views::virtualPage(page)||
           page.parent!="-"||int(page.offset)!=(pollingAlerts?0:activityOffset_)||
           page.name!=(pollingAlerts?"ALERTS":activityKind_.toStdString())){
            stop(tr("Invalid account activity reply."));
            return true;
        }
        if(pollingAlerts){
            // Persist only a timestamp. The foreground
            // and unattended workers already share an exclusive session lease.
            const auto key=folderPreferenceKey(QStringLiteral("account-alerts"));
            bool loadedMarker=false;
            if(!alertBaseline_&&!key.isEmpty()){
                const auto saved=prefs_.folderView(key,QStringLiteral("marker"),QVariantMap()).toMap();
                latestAlertTime_=saved.value("time").toULongLong();
                if(latestAlertTime_>253402300799ULL)latestAlertTime_=0;
                alertBaseline_=saved.value("checked").toBool();
                loadedMarker=alertBaseline_;
            }
            const auto before=latestAlertTime_;
            const auto beforeIds=latestAlertIds_;
            const bool initial=!alertBaseline_;
            bool newAlert=false;
            auto newest=latestAlertTime_;
            for(const auto& row:page.entries){
                const auto time=quint64(row.modified);
                const auto id=QString::fromStdString(row.id);
                if(!row.favourite&&time&&(time>latestAlertTime_||
                   (!loadedMarker&&time==latestAlertTime_&&!latestAlertIds_.contains(id))))newAlert=true;
                newest=qMax(newest,time);
            }
            if(newest>latestAlertTime_)latestAlertIds_.clear();
            latestAlertTime_=newest;
            for(const auto& row:page.entries)
                if(row.modified&&quint64(row.modified)==newest)latestAlertIds_.insert(QString::fromStdString(row.id));
            if(latestAlertIds_.size()>int(mf::drive::pageSize))latestAlertIds_=beforeIds;
            if(alertBaseline_&&newAlert)postNotification(tr("New MEGA share or contact invitation"));
            alertBaseline_=true;
            wipe(output_);
            if(!key.isEmpty()&&(initial||before!=newest))
                prefs_.setFolderView(key,QStringLiteral("marker"),QVariantMap{{"checked",true},
                    {"time",QString::number(latestAlertTime_)}});
            if(backgroundSyncMode())QTimer::singleShot(0,this,&LiveAccount::advanceUnattended);
            emit changed();
            return true;
        }
        QVariantList items;
        for(const auto& row:page.entries){
            const auto time=row.modified?QLocale().toString(
                QDateTime::fromMSecsSinceEpoch(qint64(row.modified)*1000),QLocale::ShortFormat):QString();
            items.append(QVariantMap{{"id",QString::fromStdString(row.id)},{"title",displayName(row.name)},
                {"time",time},{"unread",activityKind_=="ALERTS"&&!row.favourite}});
        }
        accountActivity_={{"kind",activityKind_},{"items",items},{"offset",int(page.offset)},
            {"more",page.offset+page.entries.size()<page.total}};
        status_.clear();
        wipe(output_);
        emit changed();
        return true;
    }
    if(publicListing){
        mf::drive::Page page;
        if(!mf::drive::decode(output_.toStdString(),page)||int(page.offset)!=requestedPublicOffset_||
           (!requestedPublicFolder_.isEmpty()&&QString::fromStdString(page.id)!=requestedPublicFolder_)||
           (action=="PUBLIC-OPEN"&&page.parent!="-")){
            stop(tr("Invalid public link preview."));
            return true;
        }
        QVariantList items;
        for(const auto& row:page.entries)
            items.append(QVariantMap{{"id",QString::fromStdString(row.id)},{"name",displayName(row.name)},
                {"directory",row.directory},{"size",row.directory?QString():storageSize(row.size)}});
        publicPreview_={{"id",QString::fromStdString(page.id)},{"parent",QString::fromStdString(page.parent)},
            {"name",displayName(page.name)},{"items",items},{"offset",int(page.offset)},
            {"folder",!mf::views::virtualPage(page)},
            {"more",page.offset+page.entries.size()<page.total}};
        status_.clear();
        wipe(output_);
        if(action=="PUBLIC-OPEN")emit publicPreviewReady(title_);
        emit changed();
        return true;
    }
    if(albumListing){
        mf::drive::Page page;
        if(!mf::drive::decode(output_.toStdString(),page)||!mf::views::virtualPage(page)||
           page.parent!="-"||int(page.offset)!=requestedAlbumOffset_||
           std::any_of(page.entries.begin(),page.entries.end(),[](const mf::drive::Entry& row){return !row.directory;})){
            stop(tr("Invalid albums reply."));
            return true;
        }
        albums_.clear();
        for(const auto& row:page.entries)
            albums_.append(QVariantMap{{"id",QString::fromStdString(row.id)},{"name",displayName(row.name)},{"linked",row.linked}});
        albumOffset_=int(page.offset);
        albumTotal_=int(page.total);
        status_.clear();
        wipe(output_);
        emit changed();
        return true;
    }
    if(nodeDetails){
        mf::cloud::NodeInfo info;
        if(!mf::cloud::decodeNodeInfo(output_.toStdString(),info)){
            stop(tr("Invalid file details reply."));
            return true;
        }
        nodeInfo_=QVariantMap{{"label",int(info.label)},{"access",QString::fromStdString(info.access)},{"linked",info.linked},
            {"path",displayName(info.path)},{"description",QString::fromStdString(info.description)}};
        wipe(output_);
        status_=nodeInfoUpdateRefused_?tr("MEGA refused at least one change. The latest values are shown."):QString();
        nodeInfoUpdateRefused_=false;
        emit changed();
        return true;
    }
    if (accessListing) {
        std::vector<mf::cloud::Member> members;
        if (!mf::cloud::decodeAccess(output_.toStdString(),members,&moreAccessMembers_)) {
            stop(tr("Invalid folder access reply."));
            return true;
        }
        for (const auto& member:members) {
            folderAccess_.append(QVariantMap{{"email",QString::fromStdString(member.email)},
                {"access",QString::fromStdString(member.access)},{"pending",member.pending}});
        }
        wipe(output_);
        folderAccessReady_=true;
        if (members.empty() && accessPage_>0) {
            fetchFolderAccess(folderAccessId_,accessPage_-1);
            return true;
        }
        status_.clear();
        emit changed();
        return true;
    }
    if (versionsListing) {
        std::vector<mf::cloud::Version> versions;
        if (!mf::cloud::decodeVersions(output_.toStdString(), versions,&moreVersions_)) {
            stop(tr("Invalid version history reply."));
            return true;
        }
        for (const auto& version : versions) {
            const auto date = version.modified ? QLocale().toString(
                QDateTime::fromMSecsSinceEpoch(qint64(version.modified) * 1000), QLocale::ShortFormat) :
                tr("Date unavailable");
            fileVersions_.append(QVariantMap{{"id", QString::fromStdString(version.id)},
                {"date", date}, {"size", storageSize(version.bytes)},{"bytes",QVariant::fromValue(qulonglong(version.bytes))},
                {"eligible",version.bytes<=mf::download::maxBytes},{"canSave",version.bytes<=mf::download::maxSavedBytes}});
        }
        wipe(output_);
        if (versions.empty() && versionPage_>0) {
            fetchFileVersions(versionFile_,versionPage_-1);
            return true;
        }
        status_ = versions.empty() ? tr("This file has no earlier versions.") : QString();
        emit changed();
        return true;
    }
    wipe(output_);
    if(action=="ACCOUNT-2FA-CHANGE"){
        fetchAccountSecurity();
        return true;
    }
    if(action=="ACCOUNT-PASSWORD"){
        append(tr("MEGA confirmed the password change."));
        return true;
    }
    if(action=="DEVICE-BACKUP"){
        fetchDeviceBackups(deviceBackupPage_);
        return true;
    }
    if(action=="CONTACT-VERIFY"){
        fetchContactSecurity(contactSecurityId_);
        return true;
    }
    if(action=="KILL-SESSION"){
        fetchAccountSessions();
        return true;
    }
    if(action=="ACTIVITY-CHANGE"){
        fetchActivity(activityKind_,0);
        return true;
    }
    if(action=="PUBLIC-IMPORT"){
        publicPreview_.clear();
        publicDestination_.clear();
        status_=tr("Public link imported.");
        emit publicImportFinished();
        refresh();
        emit changed();
        return true;
    }
    if(action.startsWith("ALBUM-")){
        if(action=="ALBUM-REMOVE"){
            refresh();
            append(tr("Item removed from album."));
        }else if(action=="ALBUM-COVER")append(tr("Album cover updated."));
        else if(action=="ALBUM-ADD")append(tr("Item added to album."));
        else fetchAlbums(0);
        return true;
    }
    if(action=="LINK-EXPIRY"){
        append(tr("Public link expiry updated."));
        return true;
    }
    if(action=="SET-NODE-INFO"){
        fetchNodeInfo(nodeInfoId_);
        return true;
    }
    if (action == "INVITE" || action == "SET-ACCESS") {
        const auto id=folderAccessId_;
        if (!id.isEmpty() && displayed(id)) fetchFolderAccess(id,action=="SET-ACCESS"?accessPage_:0);
        else append(action=="INVITE"?tr("Folder access granted or invitation sent."):tr("Folder access updated."));
        return true;
    }
    if (action == "DELETE-VERSION") {
        fetchFileVersions(versionFile_,versionPage_);
        return true;
    }
    if (action == "RESTORE-VERSION") {
        fileVersions_.clear();
        versionFile_.clear();
        status_ = tr("Earlier version restored as the current file.");
        emit versionRestored();
    } else status_ = tr("Public link imported.");
    refresh();
    emit changed();
    return true;
}

void LiveAccount::fetchNodeInfo(const QString& id)
{
    if(!active()||busy()||viewMode_=="RUBBISH"||!displayed(id))return;
    if(nodeInfoId_!=id)nodeInfoUpdateRefused_=false;
    nodeInfoId_=id;
    nodeInfo_.clear();
    cloudAction_=QStringLiteral("NODE-INFO");
    QByteArray frame="NODE-INFO "+id.toLatin1()+'\n';
    send(frame,CloudReply,15000);
}

void LiveAccount::setNodeInfo(const QString& id,int label,const QString& description)
{
    if(!active()||busy()||id!=nodeInfoId_||!displayed(id)||label<0||label>7||viewMode_=="RUBBISH")return;
    const auto access=nodeInfo_.value("access").toString();
    if(access!="OWNER"&&access!="OUTGOING")return;
    auto text=description.toUtf8();
    if(text.size()>3000||text.contains('\0')){
        append(tr("Use a description of up to 3,000 UTF-8 bytes."));
        return;
    }
    auto frame=QByteArray("SET-NODE-INFO ")+id.toLatin1()+' '+QByteArray::number(label)+' '+
        (text.isEmpty()?QByteArray("-"):text.toHex())+'\n';
    wipe(text);
    nodeInfoUpdateRefused_=false;
    cloudAction_=QStringLiteral("SET-NODE-INFO");
    send(frame,CloudReply,70000);
}
