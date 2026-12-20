bool LiveAccount::canStream(const QVariantMap& entry) const
{
    const auto bytes=entry.value("bytes").toULongLong();
    const auto kind=nativePreviewKind(QFileInfo(entry.value("name").toString()).suffix().toLower());
    return entry.value("canDownload").toBool()&&bytes&&bytes<=mf::download::maxSavedBytes&&
        (kind=="audio"||kind=="video");
}

void LiveAccount::streamCloud(const QString& id)
{
    if(!active()||busy()||screenOff_||touchLocked_||viewMode_=="RUBBISH")return;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){
        append(tr("Connect to Wi-Fi to stream this file."));
        return;
    }
    for(const auto& value:browserEntries_){
        const auto row=value.toMap();
        if(row.value("id").toString()!=id||!canStream(row))continue;
        clearPreviews();
        mediaId_=id;
        mediaName_=row.value("name").toString();
        mediaKind_=nativePreviewKind(QFileInfo(mediaName_).suffix().toLower());
        mediaBytes_=row.value("bytes").toULongLong();
        QByteArray frame="MEDIA-OPEN "+id.toLatin1()+' '+QByteArray::number(mediaBytes_)+'\n';
        status_=tr("Opening media stream…");
        send(frame,MediaOpenReply,15000);
        return;
    }
}

void LiveAccount::pumpMedia()
{
    if(!mediaStream_||!active()||busy()||screenOff_||touchLocked_)return;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){
        clearPreviews();
        append(tr("Streaming paused because Wi-Fi disconnected."));
        return;
    }
    quint64 offset=0;
    if(!mediaStream_->request(offset,mediaRequested_))return;
    QByteArray frame="MEDIA-READ "+QByteArray::number(offset)+' '+QByteArray::number(mediaRequested_)+'\n';
    send(frame,MediaReadReply,40000);
}

bool LiveAccount::handleMediaReply(bool exited)
{
    if(expected_!=MediaOpenReply&&expected_!=MediaReadReply)return false;
    const QByteArray ok("MEDIA-OK\n"),refused("MEDIA-REFUSED\n"),failed("MEDIA-FAILED\n");
    if(exited||(!ok.startsWith(output_)&&!refused.startsWith(output_)&&!failed.startsWith(output_))||output_==failed){
        stop(tr("Cloud media request could not be completed."));
        return true;
    }
    if(output_!=ok&&output_!=refused)return true;
    const bool opening=expected_==MediaOpenReply,success=output_==ok;
    wipe(output_);
    deadline_.stop();
    expected_=None;
    if(opening){
        if(!success){
            clearPreviews();
            append(tr("This media file is unavailable."));
            return true;
        }
        std::unique_ptr<MediaStream> stream(new MediaStream);
        if(!stream->listen(mediaName_,mediaBytes_)){
            clearPreviews();
            append(tr("Could not start the local media stream."));
            return true;
        }
        nativePreviewSource_=stream->url();
        mediaStream_=std::move(stream);
        mediaTimer_.start();
        status_.clear();
        emit changed();
        emit nativePreviewReady(nativePreviewSource_,mediaKind_,mediaName_,QString(),mediaId_,nextPreviewTicket());
        return true;
    }
    QByteArray data;
    if(success&&cache_){
        const auto path=QDir(cache_->path()).filePath(QString::fromLatin1(mf::media::payload));
        const auto native=QFile::encodeName(path);
        const int fd=open(native.constData(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
        if(mf::download::checkedFile(fd,mediaRequested_)){
            QFile file;
            if(file.open(fd,QIODevice::ReadOnly,QFileDevice::DontCloseHandle))
                data=file.read(qint64(mediaRequested_));
        }
        if(fd>=0)close(fd);
        if(!QFile::remove(path)){
            stop(tr("Could not clear private media staging."));
            return true;
        }
    }
    mediaRequested_=0;
    if(mediaStream_)mediaStream_->deliver(data);
    emit changed();
    return true;
}
