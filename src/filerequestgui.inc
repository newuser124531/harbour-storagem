QJsonObject LiveAccount::localFileRequests()const
{
    auto requests=offlineReady()&&offline_.accepts(accountIdentity_)?offline_.fileRequests():QJsonObject{};
    for(auto item=transientFileRequests_.begin();item!=transientFileRequests_.end();++item)
        requests.insert(item.key(),item.value());
    return requests;
}

bool LiveAccount::saveLocalFileRequests(const QJsonObject& requests)
{
    if(offlineReady()&&offline_.accepts(accountIdentity_)){
        if(!offline_.setFileRequests(accountIdentity_,requests))return false;
        transientFileRequests_={};
    }else transientFileRequests_=requests;
    return true;
}

QVariantList LiveAccount::fileRequests() const
{
    if(!active()||screenOff_||touchLocked_)return {};
    QVariantList rows;
    QSet<QString> shown;
    const auto requests=localFileRequests();
    for(auto item=requests.begin();item!=requests.end();++item){
        const auto record=item.value().toObject();
        const mf::fileRequest::Receipt receipt{record.value("page").toString().toStdString(),
                                               record.value("upload").toString().toStdString()};
        if(!mf::drive::id(item.key().toStdString())||!receipt.valid())continue;
        const auto page=QString::fromStdString(receipt.page);
        shown.insert(page);
        rows.append(QVariantMap{{"page",page},{"folder",item.key()},{"name",record.value("name").toString()},
                                {"title",requestCatalogTitles_.value(page,record.value("title").toString())}});
    }
    for(auto item=requestCatalog_.begin();item!=requestCatalog_.end();++item){
        if(shown.contains(item.key()))continue;
        rows.append(QVariantMap{{"page",item.key()},{"folder",QString()},{"name",tr("Link ending in %1").arg(item.key().right(6))},
                                {"title",requestCatalogTitles_.value(item.key(),tr("MEGA File Request"))}});
    }
    return rows;
}

QString LiveAccount::fileRequestUpload(const QString& page)const
{
    const auto listed=requestCatalog_.value(page);
    if(!listed.isEmpty())return listed;
    const auto requests=localFileRequests();
    for(auto row=requests.begin();row!=requests.end();++row){
        const auto record=row.value().toObject();
        if(record.value("page").toString()==page)return record.value("upload").toString();
    }
    return {};
}

void LiveAccount::refreshFileRequests()
{
    if(!active()||busy()||screenOff_||touchLocked_)return;
    requestCatalogAction_=QStringLiteral("LIST");
    QByteArray frame("FILE-REQUESTS\n");
    status_=tr("Loading File Requests…");
    send(frame,FileRequestCatalogReply,35000);
}

void LiveAccount::editFileRequest(const QString& page,bool copyLink)
{
    if(!active()||busy()||screenOff_||touchLocked_)return;
    const auto upload=fileRequestUpload(page);
    if(!mf::fileRequest::Receipt{page.toStdString(),upload.toStdString()}.valid())return;
    requestCatalogPage_=page;
    requestCatalogUpload_=upload;
    requestCatalogAction_=copyLink?QStringLiteral("COPY"):QStringLiteral("EDIT");
    QByteArray frame="REQUEST-DETAIL "+page.toLatin1()+' '+upload.toLatin1()+'\n';
    status_=tr("Checking the File Request…");
    send(frame,FileRequestCatalogReply,65000);
}

void LiveAccount::updateFileRequest(const QString& page,const QString& title,const QString& description,
                                    const QString& name,const QString& expiry,const QString& bytes,bool filesOnly)
{
    if(!active()||busy()||screenOff_||touchLocked_)return;
    const auto upload=fileRequestUpload(page);
    if(!mf::fileRequest::Receipt{page.toStdString(),upload.toStdString()}.valid())return;
    const auto encoded=[](const QString& text){
        const auto trimmed=text.trimmed().toUtf8();
        return trimmed.isEmpty()?QByteArray("-"):trimmed.toHex();
    };
    auto date=QDateTime::fromString(expiry.trimmed(),Qt::ISODate);
    const auto seconds=expiry.trimmed().isEmpty()?qlonglong(0):date.toMSecsSinceEpoch()/1000;
    bool validBytes=bytes.trimmed().isEmpty();
    const auto limit=validBytes?qulonglong(0):bytes.trimmed().toULongLong(&validBytes);
    if((!expiry.trimmed().isEmpty()&&(!date.isValid()||date.timeSpec()!=Qt::UTC||seconds<=0))||
       !validBytes){
        append(tr("Use an expiry in UTC and a file limit in whole bytes."));
        return;
    }
    QByteArray frame="REQUEST-UPDATE "+page.toLatin1()+' '+upload.toLatin1()+' '+encoded(title)+' '+
        encoded(description)+' '+encoded(name)+' '+QByteArray::number(seconds)+' '+
        QByteArray::number(limit)+' '+(filesOnly?'1':'0');
    mf::fileRequest::Settings checked;
    if(!mf::fileRequest::decodeSettings(mf::drive::split(frame.toStdString(),' '),checked,false)){
        append(tr("Check the text lengths and upload limits."));
        return;
    }
    requestCatalogPage_=page;
    requestCatalogUpload_=upload;
    requestCatalogAction_=QStringLiteral("UPDATE");
    status_=tr("Saving the File Request…");
    frame+='\n';
    send(frame,FileRequestCatalogReply,95000);
}

bool LiveAccount::handleFileRequestCatalogReply(bool exited)
{
    if(expected_!=FileRequestCatalogReply)return false;
    const QByteArray refused("REQUEST-REFUSED\n"),failed("REQUEST-FAILED\n");
    const bool list=requestCatalogAction_=="LIST";
    const QByteArray header=list?"REQUEST-LIST\n":"REQUEST-SETTINGS|";
    if(exited||output_==failed||output_.size()>4096||
       (!header.startsWith(output_)&&!output_.startsWith(header)&&
        !refused.startsWith(output_)&&!failed.startsWith(output_))){
        stop(tr("File Request outcome could not be confirmed."));
        return true;
    }
    if(output_!=refused&&!(list?output_.endsWith("\nEND\n"):output_.endsWith('\n')))return true;
    expected_=None;
    deadline_.stop();
    auto response=output_;
    wipe(output_);
    if(response==refused){
        append(tr("MEGA could not open this File Request."));
        return true;
    }
    if(list){
        const auto lines=response.split('\n');
        QMap<QString,QString> catalog;
        for(int i=1;i<lines.size()-2;++i){
            const auto fields=lines.at(i).split('|');
            if(fields.size()!=2||!mf::fileRequest::Receipt{fields[0].toStdString(),fields[1].toStdString()}.valid()){
                stop(tr("Invalid File Request list."));
                return true;
            }
            catalog.insert(QString::fromLatin1(fields[0]),QString::fromLatin1(fields[1]));
        }
        requestCatalog_.swap(catalog);
        status_.clear();
        emit changed();
        return true;
    }
    const auto fields=mf::drive::split(response.trimmed().toStdString(),'|');
    mf::fileRequest::Settings settings;
    if(!mf::fileRequest::decodeSettings(fields,settings,true)||
       fields[1]!=requestCatalogPage_.toStdString()||fields[2]!=requestCatalogUpload_.toStdString()){
        stop(tr("Invalid File Request settings."));
        return true;
    }
    const auto page=requestCatalogPage_;
    const auto title=displayName(settings.title);
    if(!title.isEmpty())requestCatalogTitles_[page]=title;
    if(requestCatalogAction_=="COPY"){
        if(auto* clipboard=QGuiApplication::clipboard())
            clipboard->setText(QStringLiteral("https://mega.nz/filerequest/")+page);
        append(tr("Upload link copied."));
    }else if(requestCatalogAction_=="UPDATE"){
        auto requests=localFileRequests();
        for(auto row=requests.begin();row!=requests.end();++row){
            auto record=row.value().toObject();
            if(record.value("page").toString()!=page)continue;
            record.insert(QStringLiteral("title"),title);
            row.value()=record;
            saveLocalFileRequests(requests);
            break;
        }
        append(tr("File Request updated."));
    }else{
        status_.clear();
        emit changed();
        const auto expiry=settings.expiry?QDateTime::fromMSecsSinceEpoch(qint64(settings.expiry)*1000,Qt::UTC).toString(Qt::ISODate):QString();
        emit fileRequestSettingsReady(QVariantMap{{"page",page},{"title",title},
            {"description",QString::fromStdString(settings.description)},{"name",displayName(settings.name)},
            {"expiry",expiry},{"bytes",settings.bytes?QString::number(qulonglong(settings.bytes)):QString()},
            {"filesOnly",settings.filesOnly}});
    }
    return true;
}

bool LiveAccount::canCreateFileRequest(const QString& folder) const
{
    if(!canMutate()||screenOff_||touchLocked_||!mf::drive::id(folder.toStdString()))return false;
    const auto requests=localFileRequests();
    if(requests.size()>=OfflineVault::fileRequestLimit||requests.contains(folder))return false;
    if(folder==id_)return true;
    for(const auto& item:browserEntries_){
        const auto row=item.toMap();
        if(row.value("id").toString()==folder&&row.value("directory").toBool())return true;
    }
    return false;
}

void LiveAccount::createFileRequest(const QString& folder,const QString& title,
                                   const QString& description,const QString& name)
{
    if(!canCreateFileRequest(folder))return;
    const auto heading=title.trimmed().toUtf8();
    const auto detail=description.trimmed().toUtf8();
    const auto author=name.trimmed().toUtf8();
    std::string checked;
    if(!mf::fileRequest::field(heading.toHex().toStdString(),180,false,checked)||
       !mf::fileRequest::field((detail.isEmpty()?QByteArray("-"):detail.toHex()).toStdString(),512,true,checked)||
       !mf::fileRequest::field(author.toHex().toStdString(),180,false,checked)){
        append(tr("Enter a title and display name of up to 180 bytes, and a description of up to 512 bytes."));
        return;
    }
    fileRequestFolderName_=title_;
    if(folder!=id_){
        for(const auto& item:browserEntries_){
            const auto row=item.toMap();
            if(row.value("id").toString()==folder)fileRequestFolderName_=row.value("name").toString();
        }
    }
    fileRequestFolder_=folder;
    fileRequestTitle_=QString::fromUtf8(heading);
    fileRequestAction_=QStringLiteral("CREATE");
    QByteArray frame="FILE-REQUEST CREATE "+folder.toLatin1()+' '+heading.toHex()+' '+
        (detail.isEmpty()?QByteArray("-"):detail.toHex())+' '+author.toHex()+'\n';
    status_=tr("Creating an upload-only link…");
    send(frame,FileRequestReply,70000);
}

void LiveAccount::actOnFileRequest(const QString& folder,const QString& action)
{
    if(!active()||busy()||screenOff_||touchLocked_||!mf::drive::id(folder.toStdString()))return;
    const auto record=localFileRequests().value(folder).toObject();
    const auto page=record.value("page").toString().toLatin1();
    const auto upload=record.value("upload").toString().toLatin1();
    if(!mf::fileRequest::handle(page.toStdString())||!mf::fileRequest::uploadHandle(upload.toStdString()))return;
    fileRequestAction_=action;
    fileRequestFolder_=folder;
    fileRequestPage_=QString::fromLatin1(page);
    status_=action=="STOP"?tr("Stopping file request…"):tr("Checking upload link…");
    QByteArray frame="FILE-REQUEST "+action.toLatin1()+' '+folder.toLatin1()+' '+page+' '+upload+'\n';
    send(frame,FileRequestReply,160000);
}

void LiveAccount::copyFileRequest(const QString& folder){actOnFileRequest(folder,QStringLiteral("CHECK"));}
void LiveAccount::stopFileRequest(const QString& folder){actOnFileRequest(folder,QStringLiteral("STOP"));}

void LiveAccount::stopListedFileRequest(const QString& page)
{
    if(!active()||busy()||screenOff_||touchLocked_)return;
    const auto upload=requestCatalog_.value(page);
    const mf::fileRequest::Receipt receipt{page.toStdString(),upload.toStdString()};
    if(!receipt.valid())return;
    fileRequestAction_=QStringLiteral("STOP");
    fileRequestFolder_.clear();
    fileRequestPage_=page;
    QByteArray frame="FILE-REQUEST STOP - "+page.toLatin1()+' '+upload.toLatin1()+'\n';
    status_=tr("Stopping file request…");
    send(frame,FileRequestReply,160000);
}

void LiveAccount::openWebFileRequests()
{
    if(!foreground())return;
    if(!QDesktopServices::openUrl(QUrl(QStringLiteral("https://mega.nz/fm/file-requests"))))
        append(tr("Sailfish could not open MEGA in the browser."));
}

bool LiveAccount::handleFileRequestReply(bool exited)
{
    if(expected_!=FileRequestReply)return false;
    const QByteArray header("FILE-REQUEST|"),removed("FILE-REQUEST-REMOVED\n"),
        refused("FILE-REQUEST-REFUSED\n"),failed("FILE-REQUEST-FAILED\n"),inactive("FILE-REQUEST-INACTIVE\n");
    if(output_==failed||exited||output_.size()>64||(!header.startsWith(output_)&&!output_.startsWith(header)&&
       !removed.startsWith(output_)&&!refused.startsWith(output_)&&!failed.startsWith(output_)&&!inactive.startsWith(output_))){
        stop(tr("File Request outcome could not be confirmed. Check File requests on MEGA before retrying."));
        return true;
    }
    if(!output_.endsWith('\n'))return true;
    const auto action=fileRequestAction_,folder=fileRequestFolder_,page=fileRequestPage_;
    fileRequestFolder_.clear();
    fileRequestPage_.clear();
    fileRequestAction_.clear();
    deadline_.stop();
    expected_=None;
    if(output_==refused){
        wipe(output_);
        append(action=="CREATE"?tr("MEGA declined the request. Check whether the folder already has a request, share, or public link."):
            tr("This File Request is unavailable. Check its current status on MEGA."));
        return true;
    }
    auto requests=localFileRequests();
    if((action=="STOP"&&output_==removed)||(action!="CREATE"&&output_==inactive)){
        const bool ended=output_==removed;
        wipe(output_);
        const auto oldRecord=requests.value(folder).toObject();
        if(oldRecord.value("page").toString()==page)requests.remove(folder);
        requestCatalog_.remove(page);
        requestCatalogTitles_.remove(page);
        if(saveLocalFileRequests(requests))append(ended?tr("File Request stopped."):tr("This File Request is no longer active."));
        else append(tr("MEGA stopped the File Request, but its local record could not be updated."));
        return true;
    }
    const auto fields=mf::drive::split(output_.trimmed().toStdString(),'|');
    wipe(output_);
    if(fields.size()!=3||fields[0]!="FILE-REQUEST"||!mf::fileRequest::handle(fields[1])||
       !mf::fileRequest::uploadHandle(fields[2])||(action!="CHECK"&&action!="CREATE")){
        stop(tr("Invalid File Request reply."));
        return true;
    }
    if(action=="CREATE"){
        requests.insert(folder,QJsonObject{{"name",fileRequestFolderName_},{"title",fileRequestTitle_},
            {"page",QString::fromStdString(fields[1])},{"upload",QString::fromStdString(fields[2])}});
        fileRequestTitle_.clear();fileRequestFolderName_.clear();
        if(!saveLocalFileRequests(requests)){
            append(tr("MEGA created the File Request, but its local record could not be saved. Open File requests on MEGA to manage it."));
            return true;
        }
    }
    if(auto* clipboard=QGuiApplication::clipboard()){
        clipboard->setText(QStringLiteral("https://mega.nz/filerequest/")+QString::fromStdString(fields[1]));
        append(action=="CREATE"?tr("File Request created. Upload link copied."):tr("Upload link copied."));
    }else append(tr("The File Request is active. Open it on MEGA to copy its upload link."));
    return true;
}
