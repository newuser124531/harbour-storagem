// Included by liveaccount.cpp.
namespace {
bool exactDirectory(const QString& path, bool create);
constexpr int maxSharedTextBytes = 256 * 1024;
constexpr int maxSharedTextBatchBytes = 2 * 1024 * 1024;
constexpr int removableLocation = 5;

QString removableRoot()
{
    const auto path=deviceFolders::cardRoot();
    return exactDirectory(path,false)?path:QString();
}

bool readableRemovableFile(const QString& path)
{
    return !deviceFolders::cardMount(path).isEmpty() && deviceFolders::publicPath(path);
}

QString readableDeviceFile(const QString& value)
{
    const auto path = value.startsWith(QStringLiteral("file:")) ?
        QUrl(value,QUrl::StrictMode).toLocalFile() : value;
    const QFileInfo file(path);
    if (!file.isAbsolute() || !file.isFile() || !file.isReadable() ||
        file.size() < 0 || quint64(file.size()) > mf::download::maxSavedBytes ||
        !safeName(file.fileName()) || !deviceFolders::publicPath(path)) return {};
    return path;
}

QString readableSharedPath(const QString& value)
{
    const auto path=readableDeviceFile(value);
    if (path.isEmpty() || readableRemovableFile(path)) return path;
    for (const auto location : {QStandardPaths::DocumentsLocation, QStandardPaths::DownloadLocation,
                                QStandardPaths::PicturesLocation, QStandardPaths::MoviesLocation,
                                QStandardPaths::MusicLocation}) {
        const auto root=QFileInfo(QStandardPaths::writableLocation(location)).canonicalFilePath();
        if (deviceFolders::inside(path,root)) return path;
    }
    return {};
}

QString uploadLocation(int location)
{
    if (location==removableLocation) return removableRoot();
    if (location==6) return QFileInfo(QDir::homePath()).canonicalFilePath();
    if (location==7) return QFileInfo(QDir::home().filePath(QStringLiteral("Public"))).canonicalFilePath();
    const QStandardPaths::StandardLocation locations[] = {
        QStandardPaths::DownloadLocation, QStandardPaths::DocumentsLocation,
        QStandardPaths::PicturesLocation, QStandardPaths::MoviesLocation, QStandardPaths::MusicLocation
    };
    if (location<0 || location>=int(sizeof(locations)/sizeof(locations[0]))) return {};
    const auto path=QStandardPaths::writableLocation(locations[location]);
    return path.isEmpty()?QString():QFileInfo(path).canonicalFilePath();
}

bool approvedDeviceDirectory(const QString& directory)
{
    return !directory.isEmpty() && QFileInfo(directory).isDir() && deviceFolders::publicPath(directory);
}

}

QString LiveAccount::deviceFolderRoot(int location) const
{
    return !appLocked() && !screenOff_ && !touchLocked_ ? uploadLocation(location) : QString();
}

bool LiveAccount::selectableDeviceFolder(const QString& path,bool writable) const
{
    return !screenOff_ && !touchLocked_ && !appLocked() && approvedDeviceDirectory(path) &&
        QFileInfo(path).isReadable() && (!writable || QFileInfo(path).isWritable());
}

bool LiveAccount::setDefaultStorageFolder(bool sync,const QString& path)
{
    if (screenOff_ || touchLocked_ || appLocked() || (!path.isEmpty() && !selectableDeviceFolder(path,true)))
        return false;
    prefs_.setStorageFolder(sync,path);
    return true;
}

QString LiveAccount::downloadDestination() const
{
    const auto custom=prefs_.downloadFolder();
    return custom.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::DownloadLocation):custom;
}

QVariantList LiveAccount::deviceUploadItems(int location,const QString& path) const
{
    if (screenOff_ || touchLocked_ || appLocked()) return {};
    const auto root=uploadLocation(location);
    if (root.isEmpty()) return {};
    const auto directory=path.isEmpty()?root:path;
    if ((directory!=root && !directory.startsWith(root+QLatin1Char('/'))) ||
        (directory!=removableRoot() && !approvedDeviceDirectory(directory))) return {};

    QVariantList rows;
    const auto items=QDir(directory).entryInfoList(QDir::AllEntries|QDir::NoDotAndDotDot|
        QDir::Readable|QDir::NoSymLinks,QDir::DirsFirst|QDir::Name|QDir::IgnoreCase);
    for (const auto& file:items) {
        if (!deviceFolders::publicPath(file.absoluteFilePath()) || !safeName(file.fileName()) || (!file.isDir() && (!file.isFile() ||
            file.size()<0 || quint64(file.size())>mf::download::maxSavedBytes))) continue;
        rows.append(QVariantMap{{"name",file.fileName()}, {"path",file.absoluteFilePath()},
            {"directory",file.isDir()}, {"size",file.isDir()?QString():storageSize(quint64(file.size()))}});
    }
    return rows;
}

QVariantMap LiveAccount::pickedDeviceFile(const QString& path)
{
    if (!active() || screenOff_ || touchLocked_) return {};
    const auto canonical = readableDeviceFile(path);
    if (canonical.isEmpty()) {
        append(tr("Choose a readable file from a device folder."));
        return {};
    }
    const QFileInfo file(canonical);
    return {{"name",file.fileName()},{"path",canonical},{"size",storageSize(quint64(file.size()))}};
}

void LiveAccount::uploadDeviceFiles(const QStringList& paths,const QString& folderId)
{
    if (paths.isEmpty() || screenOff_ || touchLocked_) return;
    if (canWriteShared() && viewTerm_==folderId && paths.size()==1 && !sharedUpload_ && sharedPaths_.isEmpty()) {
        const QFileInfo file(readableDeviceFile(paths.front()));
        if (file.isFile()) uploadFrom(file.absolutePath(),file.fileName(),file.fileName());
        else append(tr("Choose a readable file from a device folder."));
        return;
    }
    if (!canMutate() || id_!=folderId) {
        append(tr("Open the destination folder before uploading."));
        return;
    }
    if (sharedUpload_ || !sharedPaths_.isEmpty() || !deviceUploadDestination_.isEmpty()) {
        append(tr("Finish or discard the pending upload before adding more files."));
        return;
    }
    bool hasFolder=false;
    QSet<QString> names;
    QStringList sources;
    sources.reserve(paths.size());
    for (const auto& path : paths) {
        const bool folder=selectableDeviceFolder(path,false) && safeName(QFileInfo(path).fileName());
        const auto source=folder ? path : readableDeviceFile(path);
        const auto name=QFileInfo(source).fileName();
        if (source.isEmpty() || names.contains(name)) {
            append(tr("Choose readable files or folders with distinct names."));
            return;
        }
        names.insert(name);
        sources.append(source);
        hasFolder |= folder;
    }
    if (!hasFolder) {
        sharedPaths_=sources;
        sendSharedFiles(folderId);
        return;
    }
    if (!pendingFolderCopy().isEmpty()) {
        append(tr("Resume or remove the interrupted folder copy in Transfers."));
        return;
    }
    // Folder copies have their own journal. Run one at a time alongside ordinary files.
    deviceUploadPaths_=sources;
    deviceUploadDestination_=folderId;
    advanceDeviceUpload();
}

void LiveAccount::advanceDeviceUpload()
{
    if (deviceUploadDestination_.isEmpty()) return;
    if (deviceUploadPaths_.isEmpty()) {
        deviceUploadDestination_.clear();
        append(tr("Upload selection complete."));
        return;
    }
    if (!canMutate() || id_!=deviceUploadDestination_ || screenOff_ || touchLocked_) {
        stopDeviceUpload();
        return;
    }
    const auto path=deviceUploadPaths_.takeFirst();
    if (selectableDeviceFolder(path,false))
        copyFolderFromDevice(deviceUploadDestination_,path);
    else if (!readableDeviceFile(path).isEmpty()) {
        const QFileInfo file(path);
        uploadFrom(file.absolutePath(),file.fileName(),file.fileName());
    }
    if (!folderSync_ && expected_!=UploadReply) stopDeviceUpload();
}

void LiveAccount::stopDeviceUpload()
{
    const bool remaining=!deviceUploadPaths_.isEmpty();
    deviceUploadPaths_.clear();
    deviceUploadDestination_.clear();
    if (remaining) append(tr("Upload stopped. Items already copied were kept. Select the remaining items to try again."));
}

QStringList LiveAccount::sharedFileNames() const
{
    QStringList names;
    if (!screenOff_ && !touchLocked_) {
        for (const auto& path : sharedPaths_) names.append(QFileInfo(path).fileName());
    }
    return names;
}

void LiveAccount::setSharedUploadMessage(const QString& message)
{
    sharedUploadMessage_ = message;
    if (message.isEmpty()) emit changed();
    else append(message);
}

void LiveAccount::expectSharedItems()
{
    QTimer::singleShot(5000,this,[this] {
        if (shareIntakeSeen_) return;
        setSharedUploadMessage(tr("Sailfish Share opened Newuser Storage M without delivering a file. Try sharing from Documents or Downloads."));
        emit sharedUploadReviewRequested();
    });
}

void LiveAccount::rejectSharedLink()
{
    noteSharedLink();
    setSharedUploadMessage(tr("Share a MEGA file or folder link."));
    emit sharedUploadReviewRequested();
}

void LiveAccount::receiveSharedItems(const QVariantList& items)
{
    shareIntakeSeen_ = true;
    if (screenOff_ || touchLocked_) return;
    if (sharedUpload_ || !sharedPaths_.isEmpty()) {
        setSharedUploadMessage(tr("Finish or discard the pending shared upload before adding more files."));
        emit sharedUploadReviewRequested();
        return;
    }

    QStringList selected;
    std::unique_ptr<QTemporaryDir> textRam;
    QSet<QString> seenPaths;
    int stagedTextBytes = 0;
    for (int i = 0; i < items.size(); ++i) {
        const auto item = items.at(i).toMap();
        const auto path = item.value(QStringLiteral("path")).toString();
        if (!path.isEmpty()) {
            const auto canonical = readableSharedPath(path);
            if (!canonical.isEmpty() && !seenPaths.contains(canonical)) {
                seenPaths.insert(canonical);
                selected.append(canonical);
            }
            continue;
        }

        const auto text = item.value(QStringLiteral("text")).toString();
        if (text.isEmpty() || text.size() > maxSharedTextBytes || text.contains(QChar(0))) continue;
        auto bytes = text.toUtf8();
        if (bytes.size() > maxSharedTextBytes || bytes.size() > maxSharedTextBatchBytes - stagedTextBytes) {
            wipe(bytes);
            continue;
        }

        if (!textRam) textRam = privateRamDirectory();
        if (!textRam) {
            wipe(bytes);
            continue;
        }
        QString name = item.value(QStringLiteral("name")).toString();
        if (safeName(name) && QFileInfo(name).suffix().isEmpty()) name += QStringLiteral(".txt");
        if (!safeName(name)) name = QStringLiteral("Shared text.txt");

        const QDir directory(textRam->path());
        const auto subdir = QString::number(i);
        const auto target = directory.filePath(subdir + QLatin1Char('/') + name);
        QSaveFile file(target);
        const bool staged = directory.mkdir(subdir) && file.open(QIODevice::WriteOnly) &&
            file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
            file.write(bytes) == bytes.size() && file.commit();
        if (staged) {
            stagedTextBytes += bytes.size();
            selected.append(target);
        }
        wipe(bytes);
    }
    if (selected.isEmpty()) {
        setSharedUploadMessage(tr("Newuser Storage M could not read the shared items. Share a file from Documents or Downloads, or send plain text."));
    } else {
        sharedTextRam_ = std::move(textRam);
        sharedPaths_ = selected;
        setSharedUploadMessage(selected.size() < items.size() ?
            tr("Some items could not be read. Review the files below before uploading.") : QString());
    }
    emit sharedUploadReviewRequested();
}

void LiveAccount::sendSharedFiles(const QString& folderId)
{
    if (sharedPaths_.isEmpty() || sharedUpload_) return;
    if (!canMutate() || folderId != id_ || screenOff_ || touchLocked_) {
        setSharedUploadMessage(tr("Wait for the destination folder to load, then try again."));
        return;
    }
    if (!queuedUploadFolder_.isEmpty() && queuedUploadFolder_ != id_) {
        setSharedUploadMessage(tr("Open the original destination folder to resume this upload."));
        return;
    }
    const auto previousFolder = queuedUploadFolder_;
    const auto previousLabel = queuedUploadLabel_;
    queuedUploadFolder_ = folderId;
    queuedUploadLabel_ = title_;
    if (offlineReady() && !persistUploadBatch()) {
        queuedUploadFolder_ = previousFolder;
        queuedUploadLabel_ = previousLabel;
        setSharedUploadMessage(tr("Could not save the protected upload queue."));
        return;
    }
    sharedDestination_ = folderId;
    sharedUpload_ = true;
    sharedUploadMessage_ = tr("Uploading shared files…");
    continueSharedFiles();
}

void LiveAccount::continueSharedFiles()
{
    if (!sharedUpload_) return;
    if (!canMutate() || sharedPaths_.isEmpty() || id_ != sharedDestination_) {
        sharedUpload_ = false;
        sharedDestination_.clear();
        setSharedUploadMessage(tr("Upload paused. Open the destination and tap Upload here to continue."));
        return;
    }
    const QFileInfo file(sharedPaths_.first());
    // Shared text is staged in a separate private subdirectory for each item.
    const bool stagedText = sharedTextRam_ && QFileInfo(file.absolutePath()).absolutePath()==sharedTextRam_->path() &&
        file.canonicalFilePath()==file.absoluteFilePath();
    if (!stagedText && readableDeviceFile(file.absoluteFilePath()).isEmpty()) {
        sharedUpload_ = false;
        sharedDestination_.clear();
        setSharedUploadMessage(tr("A shared file moved or changed. Discard this batch and share the files again."));
        return;
    }
    uploadFrom(file.absolutePath(), file.fileName(), file.fileName());
    if (expected_ != UploadReply && sharedUpload_) {
        sharedUpload_ = false;
        sharedDestination_.clear();
        sharedUploadMessage_ = status_;
        emit changed();
    }
}

void LiveAccount::discardSharedFiles()
{
    if (sharedUpload_) return;
    if (offlineReady() && !offline_.uploadBatch().isEmpty() &&
        !offline_.setUploadBatch(accountIdentity_,QJsonObject())) {
        setSharedUploadMessage(tr("Could not clear the protected upload queue."));
        return;
    }
    sharedPaths_.clear();
    sharedTextRam_.reset();
    queuedUploadFolder_.clear();
    queuedUploadLabel_.clear();
    setSharedUploadMessage(tr("Shared upload discarded."));
}

void LiveAccount::restoreUploadBatch()
{
    if (sharedUpload_ || !offline_.accepts(accountIdentity_)) return;
    const auto batch = offline_.uploadBatch();
    if (batch.isEmpty()) return;
    const auto folder = batch.value("folder").toString();
    const auto paths = batch.value("paths").toArray();
    if (!mf::drive::id(folder.toStdString()) || paths.isEmpty()) return;
    QStringList remaining;
    QSet<QString> seenPaths;
    remaining.reserve(paths.size());
    for (const auto& value : paths) {
        const auto path = value.toString();
        if (!QDir::isAbsolutePath(path) || path.size() > 4096 ||
            !safeName(QFileInfo(path).fileName()) || seenPaths.contains(path)) return;
        seenPaths.insert(path);
        remaining.append(path);
    }
    const bool replacedSelection = !sharedPaths_.isEmpty() && sharedPaths_ != remaining;
    sharedTextRam_.reset();
    sharedPaths_ = remaining;
    queuedUploadFolder_ = folder;
    queuedUploadLabel_ = batch.value("label").toString();
    if (replacedSelection)
        setSharedUploadMessage(tr("Restored an earlier upload. Finish or discard it, then share the new items again."));
}

bool LiveAccount::persistUploadBatch()
{
    if (!offlineReady()) return true;
    QStringList persistent;
    const auto temporary = sharedTextRam_ ? sharedTextRam_->path() + QLatin1Char('/') : QString();
    for (const auto& path : sharedPaths_) {
        if (temporary.isEmpty() || !path.startsWith(temporary)) persistent.append(path);
    }
    if (persistent.isEmpty())
        return offline_.uploadBatch().isEmpty() || offline_.setUploadBatch(accountIdentity_,QJsonObject());
    return offline_.setUploadBatch(accountIdentity_,QJsonObject{
        {"folder",queuedUploadFolder_}, {"label",queuedUploadLabel_},
        {"paths",QJsonArray::fromStringList(persistent)}});
}

void LiveAccount::shareFile(const QString& id)
{
    startDownload(id, false, true);
}

void LiveAccount::copyLink(const QString& link)
{
    const auto url=link.toStdString();
    if (active() && !screenOff_ && !touchLocked_ &&
        (mf::sharing::publicLink(url)||mf::sharing::protectedLink(url)||mf::sharing::albumLink(url)))
        QGuiApplication::clipboard()->setText(link);
}

void LiveAccount::copyLinkPart(const QString& link,bool key)
{
    if (!active() || screenOff_ || touchLocked_ || !mf::sharing::publicLink(link.toStdString())) return;
    const int separator=link.indexOf(QLatin1Char('#'));
    QGuiApplication::clipboard()->setText(key?link.mid(separator+1):link.left(separator));
}

void LiveAccount::shareAlbum(const QString& id, bool remove)
{
    if (!active() || busy() || !mf::drive::id(id.toStdString())) return;
    if (std::none_of(albums_.cbegin(),albums_.cend(),[&](const QVariant& row){
        return row.toMap().value("id").toString()==id;
    })) return;
    linkItem_=id;
    albumLinkChange_=true;
    QByteArray frame=(remove?"ALBUM-UNLINK ":"ALBUM-LINK ")+id.toLatin1()+'\n';
    send(frame,LinkReply,35000);
}

void LiveAccount::shareLink(const QString& id, bool remove)
{
    if (!active() || busy() || viewMode_ == QStringLiteral("RUBBISH") ||
        !displayed(id) || !mf::drive::id(id.toStdString())) return;
    linkItem_=id;
    albumLinkChange_=false;
    QByteArray command = (remove ? "UNLINK " : "LINK ") + id.toLatin1() + '\n';
    send(command, LinkReply, 35000);
}

void LiveAccount::protectPublicLink(const QString& id,const QString& password)
{
    if(!active()||busy()||viewMode_=="RUBBISH"||!displayed(id))return;
    auto secret=password.toUtf8();
    if(secret.isEmpty()||secret.size()>256||secret.contains('\0')){
        wipe(secret);
        append(tr("Enter a password of up to 256 UTF-8 bytes."));
        return;
    }
    linkItem_=id;
    albumLinkChange_=false;
    auto command=QByteArray("LINK-PROTECT ")+id.toLatin1()+' '+secret.toHex()+'\n';
    wipe(secret);
    send(command,LinkReply,35000);
}

void LiveAccount::expirePublicLink(const QString& id,int days)
{
    if(!active()||busy()||viewMode_=="RUBBISH"||!displayed(id)||days<0||days>3650)return;
    const auto expiry=days?QDateTime::currentMSecsSinceEpoch()/1000+qint64(days)*86400:0;
    cloudAction_=QStringLiteral("LINK-EXPIRY");
    auto frame=QByteArray("LINK-EXPIRY ")+id.toLatin1()+' '+QByteArray::number(expiry)+'\n';
    send(frame,CloudReply,35000);
}

void LiveAccount::setThumbnailCandidates(const QStringList& ids)
{
    thumbnailCandidates_ = ids.mid(0, int(mf::drive::pageSize));
    if (!thumbnailCandidates_.isEmpty() && thumbnailAttempts_.size()>=96) {
        const auto previous=thumbnailAttempts_.values();
        bool changed=false;
        for (const auto& id:previous) {
            if (id==thumbnailId_ || thumbnailCandidates_.contains(id)) continue;
            thumbnailAttempts_.remove(id);
            const auto url=thumbnails_.take(id);
            if (!url.isEmpty()) {
                QFile::remove(url.toLocalFile());
                changed=true;
            }
        }
        if (changed) emit thumbnailsChanged();
    }
    if (thumbnailCandidates_.isEmpty()) thumbnailTimer_.stop();
    else if (!thumbnailTimer_.isActive()) thumbnailTimer_.start();
}

QUrl LiveAccount::thumbnail(const QString& id) const
{
    return active() && !screenOff_ && !touchLocked_ ? thumbnails_.value(id) : QUrl();
}

void LiveAccount::fetchNextThumbnail()
{
    if (!active() || busy() || screenOff_ || touchLocked_ || !cache_ ||
        viewMode_ == QStringLiteral("RUBBISH")) return;
    for (const auto& id : thumbnailCandidates_) {
        if (thumbnailAttempts_.contains(id) || !displayed(id) || !mf::drive::id(id.toStdString()))
            continue;
        if (thumbnailAttempts_.size() >= 256) break;
        thumbnailAttempts_.insert(id);
        thumbnailId_ = id;
        QByteArray command = "THUMBNAIL " + id.toLatin1() + '\n';
        send(command, ThumbnailReply, 35000);
        return;
    }
    thumbnailTimer_.stop();
}

namespace {
const QString rawPreviewWorker=QStringLiteral("/usr/share/harbour-storagem/libexec/drivefish-preview");

bool canPreviewRaw(const QString& suffix)
{
    static const QStringList raw={"dng","cr2","cr3","crw","nef","nrw","arw","raf","rw2","orf","pef","srw","raw"};
    return raw.contains(suffix) && QFileInfo(rawPreviewWorker).isExecutable();
}

bool loadRawPreview(const QString& source,const QString& target)
{
    if(QFileInfo(source).size()>160*1024*1024)return false;
    QProcess decoder;
    QProcessEnvironment environment;
    environment.insert(QStringLiteral("LC_ALL"),QStringLiteral("C"));
    decoder.setProcessEnvironment(environment);
    decoder.setStandardInputFile(QStringLiteral("/dev/null"));
    decoder.setStandardErrorFile(QStringLiteral("/dev/null"));
    decoder.start(rawPreviewWorker,QStringList{source});
    if(!decoder.waitForStarted(1500))return false;
    if(!decoder.waitForFinished(14000)){
        decoder.kill();
        decoder.waitForFinished(1500);
        return false;
    }
    if(decoder.exitStatus()!=QProcess::NormalExit||decoder.exitCode()!=0)return false;
    auto encoded=decoder.readAllStandardOutput();
    QImage decoded;
    if(encoded.size()<=8*1024*1024){
        QBuffer buffer(&encoded);
        if(buffer.open(QIODevice::ReadOnly)){
            QImageReader reader(&buffer);
            const auto format=reader.format();
            const auto size=reader.size();
            if((format=="ppm"||format=="jpeg")&&size.isValid()&&size.width()<=16000&&size.height()<=16000&&
               qint64(size.width())*size.height()<=64000000){
                reader.setAutoTransform(true);
                reader.setScaledSize(size.boundedTo(size.scaled(1600,1600,Qt::KeepAspectRatio)));
                decoded=reader.read();
            }
        }
    }
    wipe(encoded);
    return !decoded.isNull()&&decoded.save(target,"PNG");
}

bool loadPreview(const QString& source, const QString& destination, int maximumSide)
{
    QImageReader reader(source);
    reader.setDecideFormatFromContent(true);
    const auto format = reader.format().toLower();
    if (format != "jpeg" && format != "png" && format != "webp" &&
        format != "gif" && format != "heic" && format != "heif" && format != "hif" &&
        format != "avif" && format != "tiff" && format != "tif" &&
        format != "dng" && format != "cr2" && format != "cr3" &&
        format != "nef" && format != "arw" && format != "raf" &&
        format != "rw2" && format != "orf" && format != "raw") return false;
    const auto dim = reader.size();
    const bool scaledJpeg = format=="jpeg" && reader.supportsOption(QImageIOHandler::ScaledSize);
    const auto pixelLimit = scaledJpeg ? 120000000 : 12000000;
    const auto sideLimit = scaledJpeg ? 20000 : 8192;
    if (!dim.isValid() || dim.width() > sideLimit || dim.height() > sideLimit ||
        qint64(dim.width()) * dim.height() > pixelLimit) return false;
    reader.setAutoTransform(true);
    if (dim.width() > maximumSide || dim.height() > maximumSide)
        reader.setScaledSize(dim.scaled(maximumSide, maximumSide, Qt::KeepAspectRatio));
    const auto image = reader.read();
    return !image.isNull() && image.save(destination, "PNG");
}

bool previewImage(const QString& suffix)
{
    if (suffix=="jpg" || suffix=="jpeg" || suffix=="png" || suffix=="webp" || suffix=="bmp") return true;
    if(canPreviewRaw(suffix))return true;
    if (suffix=="heic" || suffix=="heif" || suffix=="hif") {
        const auto formats = QImageReader::supportedImageFormats();
        return formats.contains("hif") || formats.contains("heif") || formats.contains("heic");
    }
    static const QStringList optional={"gif","avif","tiff","tif","dng","cr2","cr3","nef","arw","raf","rw2","orf","raw"};
    return optional.contains(suffix) && QImageReader::supportedImageFormats().contains(suffix.toLatin1());
}

bool previewText(const QString& suffix)
{
    static const QStringList text = {
        "txt","md","markdown","rst","adoc","csv","tsv","log",
        "py","pyw","tex","sty","cls","bib","sh","bash","zsh","fish",
        "js","mjs","cjs","ts","jsx","tsx","qml","json","jsonl","yaml","yml","toml","ini","cfg","conf",
        "xml","svg","html","htm","css","scss","sql","c","cc","cpp","h","hpp","java","kt","rs","go","rb","r","lua"
    };
    return text.contains(suffix);
}

QString nativePreviewKind(const QString& suffix)
{
    if (suffix=="pdf") return QStringLiteral("pdf");
    if (mf::supportsOfficePreview(suffix) || suffix=="csv" ||
        suffix=="doc" || suffix=="rtf" || suffix=="xls" || suffix=="ppt") return QStringLiteral("office");
    if (suffix=="mp4" || suffix=="m4v" || suffix=="webm" || suffix=="mkv" || suffix=="mov" ||
        suffix=="hevc" || suffix=="h265")
        return QStringLiteral("video");
    if (suffix=="mp3" || suffix=="wav" || suffix=="flac" || suffix=="ogg" || suffix=="opus" || suffix=="m4a")
        return QStringLiteral("audio");
    return {};
}

const auto viewerStagePrefix = QStringLiteral(".drivefish-preview-");
const auto viewerStageMarker = QStringLiteral(".drivefish-owner");
const QByteArray viewerStageVersion("drivefish-preview-v1\n");

QString systemPreviewDirectory(const QString& suffix)
{
    static const QStringList documents = {
        "pdf","doc","docx","odt","rtf","txt","xls","xlsx","ods","csv","ppt","pptx","odp"
    };
    static const QStringList pictures = {"jpeg","jpg","png","gif","tiff","tif","bmp"};
    static const QStringList videos = {"mp4","m4v","mov","3gp"};
    if (documents.contains(suffix))
        return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (pictures.contains(suffix))
        return QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (videos.contains(suffix))
        return QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
}

bool canPreviewLocalFile(const QString& name, quint64 bytes)
{
    if (!bytes || bytes > mf::download::maxBytes) return false;
    const auto suffix = QFileInfo(name).suffix().toLower();
    const auto kind = nativePreviewKind(suffix);
#ifdef STORAGEM_STORE
    if (kind == "pdf") return bytes <= mf::maxOfficePreviewBytes;
#endif
    if (kind == "office") return bytes <= mf::maxOfficePreviewBytes;
    return previewImage(suffix) || !kind.isEmpty() ||
        (previewText(suffix) && bytes <= 256 * 1024);
}

QUrl stageNativePreview(const QString& source, const QString& suffix, quint64 bytes, const QDir& directory)
{
    const QFileInfo input(source);
    if (!input.isFile() || input.isSymLink() || !bytes || quint64(input.size())!=bytes) return {};
    const auto path=directory.filePath(QStringLiteral("preview.")+suffix);
    return QFile::rename(source,path) ? QUrl::fromLocalFile(path) : QUrl();
}

QByteArray editablePhotoFormat(const QString& suffix)
{
    if (suffix == "jpg" || suffix == "jpeg") return "jpeg";
    if (suffix == "tif" || suffix == "tiff") return "tiff";
    if (suffix == "png" || suffix == "bmp" || suffix == "webp") return suffix.toLatin1();
    return {};
}

bool editablePhoto(const QString& path, const QString& suffix)
{
    const auto format = editablePhotoFormat(suffix);
    if (format.isEmpty() || !QImageWriter::supportedImageFormats().contains(format) ||
        QFileInfo(path).size() > 48 * 1024 * 1024) return false;
    QImageReader reader(path);
    const auto size = reader.size();
    const auto actual = reader.format().toLower();
    return size.isValid() && qint64(size.width()) * size.height() <= 50000000 &&
        (actual == format || (actual == "tif" && format == "tiff")) && reader.imageCount() <= 1;
}

QUrl stagePhotoOriginal(const QString& source, const QString& suffix, const QDir& directory)
{
    if (!editablePhoto(source, suffix)) return {};
    const auto path = directory.filePath(QStringLiteral("original.") + suffix);
    return QFile::rename(source, path) ? QUrl::fromLocalFile(path) : QUrl();
}

bool readFilePreview(const QString& source, const QString& name, quint64 bytes,
                     const QDir& directory, QUrl& url, QString& text)
{
    const QFileInfo inputInfo(source);
    if (!inputInfo.isFile() || inputInfo.isSymLink() || quint64(inputInfo.size()) != bytes) return false;
    const auto suffix = QFileInfo(name).suffix().toLower();
    if (previewImage(suffix)) {
        if (suffix=="gif" && bytes<=8*1024*1024) {
            QImageReader reader(source);
            const auto size=reader.size();
            if (reader.format().toLower()=="gif" && size.isValid() && reader.supportsAnimation() &&
                qint64(size.width())*size.height()<=2000000) {
                const int frames=reader.imageCount();
                const auto animated=directory.filePath(QStringLiteral("preview.gif"));
                if (frames>1 && frames<=300 && QFile::copy(source,animated)) {
                    url=QUrl::fromLocalFile(animated);
                    return true;
                }
            }
        }
        const auto image = directory.filePath(QStringLiteral("preview.png"));
        if (!(canPreviewRaw(suffix)&&loadRawPreview(source,image))&&!loadPreview(source,image,1600))return false;
        url = QUrl::fromLocalFile(image);
        return true;
    }
    if (!previewText(suffix) || bytes > 256 * 1024) return false;
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly)) return false;
    auto data = input.read(qint64(bytes) + 1);
    if (quint64(data.size()) != bytes) return false;
    const QByteArray utf16le("\xff\xfe", 2), utf16be("\xfe\xff", 2);
    if (data.startsWith(utf16le) || data.startsWith(utf16be)) {
        if (data.size()<4 || data.size()%2) return false;
        const auto codec=QTextCodec::codecForName(data.startsWith(utf16le)?"UTF-16LE":"UTF-16BE");
        if (!codec) return false;
        QTextCodec::ConverterState state;
        text=codec->toUnicode(data.constData()+2,data.size()-2,&state);
        return !state.invalidChars && !text.contains(QChar(0)) && !text.isEmpty();
    }
    if (data.startsWith(QByteArray("\xef\xbb\xbf", 3))) data.remove(0,3);
    if (data.contains('\0')) return false;
    text = QString::fromUtf8(data);
    return text.toUtf8() == data && !text.isEmpty();
}
}

bool LiveAccount::handleSharingReply(bool exited)
{
    if (expected_ != LinkReply && expected_ != ThumbnailReply) return false;
    if (exited || output_.size() > 300) {
        stop(tr("Invalid sharing or thumbnail reply."));
        return true;
    }
    if (!output_.endsWith('\n')) return true;
    const auto kind = expected_;
    expected_ = None;
    deadline_.stop();
    if (kind == LinkReply) {
        const auto line = output_.trimmed();
        const auto id=linkItem_;
        const bool album=albumLinkChange_;
        linkItem_.clear();
        albumLinkChange_=false;
        wipe(output_);
        const auto setLinkState=[&](bool linked){
            if(id.isEmpty())return;
            const auto update=[&](QVariantList& rows){
                for(auto& value:rows){
                    auto row=value.toMap();
                    if(row.value("id").toString()!=id)continue;
                    row.insert(QStringLiteral("linked"),linked);
                    value=row;
                }
            };
            if(album)update(albums_);
            else {
                for(auto* rows:{&entries_,&browserEntries_,&browserSelection_})update(*rows);
                for(auto& rows:browserRows_)update(rows);
            }
        };
        if (line == "LINK-REMOVED") {
            setLinkState(false);
            if (!album&&viewMode_=="LINKS") refresh();
            append(tr("Public link removed."));
        }
        else if (line == "LINK-REFUSED") append(tr("The public link could not be changed."));
        else if (line.startsWith("LINK ") &&
                 (mf::sharing::publicLink(line.mid(5).toStdString())||mf::sharing::protectedLink(line.mid(5).toStdString()))) {
            setLinkState(true);
            emit changed();
            if (active() && !screenOff_ && !touchLocked_) emit publicLinkReady(QString::fromLatin1(line.mid(5)),id);
        } else if (line.startsWith("ALBUM-LINK ") && mf::sharing::albumLink(line.mid(11).toStdString())) {
            setLinkState(true);
            emit changed();
            if (active() && !screenOff_ && !touchLocked_) emit publicLinkReady(QString::fromLatin1(line.mid(11)),QString());
        } else stop(tr("Invalid public link reply."));
        return true;
    }

    const bool available = output_ == "THUMBNAIL-OK\n";
    const bool missing = output_ == "THUMBNAIL-NONE\n";
    wipe(output_);
    if (!cache_ || (!available && !missing)) {
        stop(tr("Invalid thumbnail reply."));
        return true;
    }
    if (available) {
        const QDir dir(cache_->path());
        const auto source = dir.filePath(QString::fromLatin1(mf::sharing::thumbnailFile));
        const auto destination = dir.filePath(QStringLiteral("thumbnail-") + thumbnailId_ + QStringLiteral(".png"));
        if (loadPreview(source, destination, 240)) {
            thumbnails_.insert(thumbnailId_, QUrl::fromLocalFile(destination));
            emit thumbnailsChanged();
        }
        if (!QFile::remove(source)) {
            stop(tr("Could not clear thumbnail staging."));
            return true;
        }
    }
    thumbnailId_.clear();
    emit changed();
    return true;
}

void LiveAccount::clearPreviews()
{
    thumbnailTimer_.stop();
    thumbnailCandidates_.clear();
    thumbnailAttempts_.clear();
    thumbnails_.clear();
    thumbnailId_.clear();
    clearFilePreview();
    mediaId_.clear();mediaName_.clear();mediaKind_.clear();mediaBytes_=mediaRequested_=0;
    previewNode_.clear();
    comparisonPending_=false;
    comparisonRam_.reset();syncComparison_.clear();comparisonName_.clear();comparisonBytes_=0;
    emit previewCleared();
    emit thumbnailsChanged();
}

namespace {
constexpr quint64 comparisonLimit=8*1024*1024;

QVariantMap readComparisonSample(const QString& source,const QString& name,quint64 bytes,const QDir& dir)
{
    if(!bytes||bytes>comparisonLimit)return {};
    const auto suffix=QFileInfo(name).suffix().toLower();
    if(nativePreviewKind(suffix)=="office"){
        const auto document=stageNativePreview(source,suffix,bytes,dir);
        if(document.isEmpty())return {};
        const auto preview=mf::readOfficePreview(document.toLocalFile());
        return preview.text.isEmpty()?QVariantMap():QVariantMap{{"text",preview.text.left(20*1024)}};
    }
    QUrl image;
    QString text;
    if(!readFilePreview(source,name,bytes,dir,image,text))return {};
    return {{"text",text.left(20*1024)},{"image",image}};
}
}

void LiveAccount::clearSyncComparison()
{
    comparisonRam_.reset();
    syncComparison_.clear();
    emit changed();
}

void LiveAccount::compareSyncConflict(const QString& rule,const QString& path)
{
    if(!canSync()||comparisonPending_||!cache_)return;
    QVariantMap conflict;
    for(const auto& value:resolvableConflicts_){
        const auto row=value.toMap();
        if(row.value("path").toString()==path&&row.value("rule").toString()==rule){conflict=row;break;}
    }
    if(conflict.isEmpty()||conflict.value("deletion").toBool())return;
    const auto name=QFileInfo(path).fileName();
    if(!safeName(name))return;
    auto ram=privateRamDirectory();
    if(!ram){append(tr("Private RAM storage is unavailable."));return;}
    const QDir dir(ram->path());
    if(!dir.mkdir("local")||!dir.mkdir("cloud"))return;
    const QDir local(dir.filePath("local"));
    comparisonRam_=std::move(ram);
    syncComparison_={{"path",path}};
    const auto config=offline_.syncRules().value(rule).toObject();
    const auto root=syncRoot(config);
    const auto filename=QDir(root).filePath(path);
    const auto parent=QFileInfo(filename).absolutePath();
    const auto localBytes=conflict.value("localBytes").toULongLong();
    std::uint64_t copied=0;
    QVariantMap localSample;
    if(!root.isEmpty()&&filename.startsWith(root+'/')&&approvedDeviceDirectory(parent)&&
       localBytes<=comparisonLimit&&mf::upload::stage(QFile::encodeName(parent).toStdString(),
           QFile::encodeName(name).toStdString(),QFile::encodeName(local.path()).toStdString(),copied)){
        const auto staged=local.filePath(QString::fromLatin1(mf::upload::payload));
        if(copied==localBytes&&fileHash(staged)==conflict.value("localHash").toByteArray())
            localSample=readComparisonSample(staged,name,copied,local);
    }
    syncComparison_.insert("local",localSample);
    const auto remote=conflict.value("cloud").toString(), folder=conflict.value("cloudParent").toString();
    const auto bytes=conflict.value("cloudBytes").toULongLong();
    if(!bytes||bytes>comparisonLimit||(prefs_.wifiTransfers()&&!wifiAvailable())||
       !mf::drive::id(remote.toStdString())||!mf::drive::id(folder.toStdString())||!prepareProgress(bytes)){
        emit changed();return;
    }
    comparisonBytes_=bytes;comparisonName_=name;comparisonPending_=true;
    QByteArray frame="QUEUED-GET "+folder.toLatin1()+' '+remote.toLatin1()+' '+name.toUtf8().toHex()+' '+QByteArray::number(bytes)+'\n';
    send(frame,DownloadReply,630000);
}

void LiveAccount::finishSyncComparison(bool success)
{
    comparisonPending_=false;
    if(!cache_)return;
    const auto payload=QDir(cache_->path()).filePath(QString::fromLatin1(mf::download::payload));
    if(success&&comparisonRam_&&active()&&!screenOff_&&!touchLocked_){
        const QDir dir(QDir(comparisonRam_->path()).filePath("cloud"));
        syncComparison_.insert("cloud",readComparisonSample(payload,comparisonName_,comparisonBytes_,dir));
    }
    if(QFileInfo::exists(payload)&&!QFile::remove(payload)){
        stop(tr("Could not clear the private comparison preview."));return;
    }
    comparisonName_.clear();comparisonBytes_=0;
    emit changed();
}

void LiveAccount::clearSystemPreview()
{
    systemPreviewTimer_.stop();
    systemPreview_.reset();
    handedOffPreview_ = false;
}

void LiveAccount::clearStaleSystemPreviews() const
{
    // Hidden directories keep temporary viewer files out of the media index.
    const QStandardPaths::StandardLocation places[] = {
        QStandardPaths::DocumentsLocation, QStandardPaths::PicturesLocation, QStandardPaths::MoviesLocation,
        QStandardPaths::DownloadLocation
    };
    static const QRegularExpression stageName(QStringLiteral("^\\.drivefish-preview-[A-Za-z0-9]{6}$"));
    for (const auto place : places) {
        const auto directory = QStandardPaths::writableLocation(place);
        if (!approvedDeviceDirectory(directory)) continue;
        const auto stages = QDir(directory).entryInfoList({viewerStagePrefix + QLatin1Char('*')},
            QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot | QDir::NoSymLinks);
        for (const auto& entry : stages) {
            if (!stageName.match(entry.fileName()).hasMatch() ||
                entry.lastModified().secsTo(QDateTime::currentDateTime()) < 600) continue;
            const auto path = QFile::encodeName(entry.absoluteFilePath());
            const int fd = open(path.constData(), O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW);
            if (fd < 0) continue;
            const bool owned = mf::download::privateDirectory(fd);
            close(fd);
            if (!owned) continue;
            QDir stage(entry.absoluteFilePath());
            const QFileInfo markerInfo(stage.filePath(viewerStageMarker));
            if (!markerInfo.isFile() || markerInfo.isSymLink()) continue;
            QFile marker(markerInfo.filePath());
            if (!marker.open(QIODevice::ReadOnly)) continue;
            const bool marked = marker.read(viewerStageVersion.size() + 1) == viewerStageVersion;
            marker.close();
            if (marked) stage.removeRecursively();
        }
    }
}

bool LiveAccount::openSystemPreview(const QString& source, const QString& name, quint64 bytes)
{
    if (!foreground() || screenOff_ || touchLocked_ || !safeName(name)) return false;
    auto directory = systemPreviewDirectory(QFileInfo(name).suffix().toLower());
    if (!approvedDeviceDirectory(directory))
        directory = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!approvedDeviceDirectory(directory)) return false;
    std::unique_ptr<QTemporaryDir> stage(new QTemporaryDir(
        QDir(directory).filePath(viewerStagePrefix + QStringLiteral("XXXXXX"))));
    if (!stage->isValid()) return false;
    QFile marker(QDir(stage->path()).filePath(viewerStageMarker));
    if (!marker.open(QIODevice::WriteOnly) || marker.write(viewerStageVersion) != viewerStageVersion.size() ||
        !marker.flush()) return false;
    marker.close();
    auto fileName = name;
    if (publishDownload(source, stage->path(), fileName, bytes, false) != mf::download::Save::Complete)
        return false;
    const auto file = QUrl::fromLocalFile(QDir(stage->path()).filePath(fileName));
    clearSystemPreview();
    systemPreview_ = std::move(stage);
    systemPreviewTimer_.start(int(mf::lifecycle::backgroundLimitMs));
    if (QDesktopServices::openUrl(file)) return true;
    clearSystemPreview();
    return false;
}

void LiveAccount::clearFilePreview()
{
    if (previewEdit_.cancelled) previewEdit_.cancelled->store(true);
    previewTicket_ = 0;
    nativePreviewSource_ = QUrl();
    previewEdit_ = {};
    mediaTimer_.stop();
    mediaStream_.reset();
    previewRam_.reset();
}

void LiveAccount::releasePreview(int ticket)
{
    if (ticket && ticket == previewTicket_) clearFilePreview();
}

void LiveAccount::releasePreviewWhenDestroyed(QObject* viewer, int ticket)
{
    if (viewer && ticket && ticket == previewTicket_)
        connect(viewer, &QObject::destroyed, this, [this, ticket] {
            if (!previewEdit_.exportingPdf) releasePreview(ticket);
        });
}

void LiveAccount::setPreviewEdit(const QUrl& photo, const QString& name, const QString& node, const QString& account)
{
    if (!safeName(name) || (photo.isEmpty() && QFileInfo(nativePreviewSource_.toLocalFile()).suffix() != "pdf"))
        return;
    previewEdit_.photo = photo;
    previewEdit_.name = name;
    previewEdit_.node = node;
    previewEdit_.account = account;
}

bool LiveAccount::hasPreviewEdit(int ticket) const
{
    return previewRam_ && ticket && ticket == previewTicket_ && !previewEdit_.name.isEmpty() &&
        foreground() && !screenOff_ && !touchLocked_;
}

QVariantMap LiveAccount::previewEditInfo(int ticket) const
{
    if (!hasPreviewEdit(ticket)) return {};
    return {{"name", previewEdit_.name}, {"photo", previewEdit_.photo},
        {"canVersion", mf::drive::id(previewEdit_.node.toStdString())}};
}

QUrl LiveAccount::preparePreviewEdit(int ticket)
{
    if (!hasPreviewEdit(ticket) || !previewEdit_.output.isEmpty() || busy()) return {};
    const auto source = previewEdit_.photo.isEmpty() ? nativePreviewSource_ : previewEdit_.photo;
    const QFileInfo file(source.toLocalFile());
    if (!file.isFile() || file.isSymLink() || file.size() <= 0) return {};
    const QDir dir(previewRam_->path());
    if (QStorageInfo(dir.path()).bytesAvailable() < file.size() + 8 * 1024 * 1024) {
        append(tr("Not enough private preview space."));
        return {};
    }
    if (!storeBuild() && !previewEdit_.photo.isEmpty() && !galleryScratch_) {
        // Gallery uses QDir::tempPath for intermediates before writing its target.
        auto scratch = privateRamDirectory();
        if (!scratch || !qputenv("TMPDIR", QFile::encodeName(scratch->path()))) {
            append(tr("Private RAM storage is unavailable."));
            return {};
        }
        galleryScratch_ = std::move(scratch);
    }
    previewEdit_.output = dir.filePath(QStringLiteral("edited.") + file.suffix());
    previewEdit_.exportingPdf = previewEdit_.photo.isEmpty();
    return QUrl::fromLocalFile(previewEdit_.output);
}

bool LiveAccount::renderPhotoEdit(int ticket, QRectF crop, int turns, int brightness, int contrast)
{
    if (!storeBuild() || !hasPreviewEdit(ticket) || busy() ||
        previewEdit_.cancelled || previewEdit_.output.isEmpty() || !previewEdit_.photo.isLocalFile() ||
        turns < 0 || turns > 3 || brightness < -100 || brightness > 100 ||
        contrast < -100 || contrast > 100 || !crop.isValid() ||
        !QRectF(0, 0, 1, 1).contains(crop) || crop.width() < 0.01 || crop.height() < 0.01) return false;
    const auto source = previewEdit_.photo.toLocalFile();
    const auto target = previewEdit_.output;
    const auto cancelled = std::make_shared<std::atomic_bool>(false);
    previewEdit_.cancelled = cancelled;
    auto* job = new QFutureWatcher<bool>(this);
    connect(job, &QFutureWatcher<bool>::finished, this, [this, job, ticket] {
        const bool ok = job->result() && previewEditReady(ticket);
        job->deleteLater();
        emit photoEditRendered(ticket, ok);
    });
    job->setFuture(QtConcurrent::run([source, target, crop, turns, brightness, contrast, cancelled] {
        const QFileInfo file(source);
        if (cancelled->load() || !editablePhoto(source, file.suffix())) return false;
        QImageReader reader(source);
        reader.setAutoTransform(true);
        auto photo = reader.read();
        if (photo.isNull() || cancelled->load()) return false;
        if (turns) photo = photo.transformed(QTransform().rotate(turns * 90));
        if (photo.isNull()) return false;
        const QRect area = QRectF(crop.x() * photo.width(), crop.y() * photo.height(),
            crop.width() * photo.width(), crop.height() * photo.height()).toAlignedRect()
            .intersected(photo.rect());
        if (area.isEmpty()) return false;
        if (area != photo.rect()) photo = photo.copy(area);
        if (photo.isNull()) return false;
        if (brightness || contrast) {
            photo = photo.convertToFormat(QImage::Format_ARGB32);
            if (photo.isNull()) return false;
            const auto adjust = [brightness, contrast](int v) {
                return qBound(0, 128 + (v - 128) * (100 + contrast) / 100 + brightness, 255);
            };
            int table[256];
            for (int value = 0; value < 256; ++value) table[value] = adjust(value);
            for (int y = 0; y < photo.height(); ++y) {
                if (cancelled->load()) return false;
                auto* pixels = reinterpret_cast<QRgb*>(photo.scanLine(y));
                for (int x = 0; x < photo.width(); ++x) {
                    const auto p = pixels[x];
                    pixels[x] = qRgba(table[qRed(p)], table[qGreen(p)], table[qBlue(p)], qAlpha(p));
                }
            }
        }
        QSaveFile output(target);
        output.setDirectWriteFallback(false);
        if (cancelled->load() || !output.open(QIODevice::WriteOnly) ||
            !output.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) return false;
        QImageWriter writer(&output, editablePhotoFormat(file.suffix()));
        return writer.write(photo) && !cancelled->load() && output.size() > 0 &&
            quint64(output.size()) <= mf::download::maxBytes && output.commit();
    }));
    return true;
}

bool LiveAccount::previewEditReady(int ticket) const
{
    if (!hasPreviewEdit(ticket) || previewEdit_.output.isEmpty()) return false;
    const QFileInfo result(previewEdit_.output);
    if (!result.isFile() || result.isSymLink() || result.size() <= 0 ||
        quint64(result.size()) > mf::download::maxBytes) return false;
    if (previewEdit_.exportingPdf) {
        // Documents commits the annotated file atomically when its renderer exits.
        QFile saved(result.filePath());
        return saved.open(QIODevice::ReadOnly) && saved.read(5) == QByteArrayLiteral("%PDF-");
    }
    return editablePhoto(result.filePath(), result.suffix());
}

void LiveAccount::discardPreviewEdit(int ticket)
{
    if (!ticket || ticket != previewTicket_) return;
    if (previewEdit_.cancelled) previewEdit_.cancelled->store(true);
    if (previewEdit_.exportingPdf) {
        releasePreview(ticket);
    } else {
        if (!previewEdit_.output.isEmpty() && QFileInfo::exists(previewEdit_.output) &&
            !QFile::remove(previewEdit_.output)) {
            releasePreview(ticket);
            return;
        }
        previewEdit_.output.clear();
        previewEdit_.cancelled.reset();
    }
}

bool LiveAccount::savePreviewEdit(int ticket, bool newVersion, const QString& folder, const QString& name)
{
    if (!active() || busy() || !cache_ || queueRunning_ || sharedUpload_ || !previewEditReady(ticket) ||
        previewEdit_.account.isEmpty() || previewEdit_.account != accountIdentity_) return false;
    if (prefs_.wifiTransfers() && !wifiAvailable()) {
        append(tr("Connect to Wi-Fi to upload this edit."));
        return false;
    }
    const auto key = newVersion ? previewEdit_.node : folder;
    const auto filename = newVersion ? previewEdit_.name : name;
    if (!mf::drive::id(key.toStdString()) || (!newVersion && (!canMutate() || key != id_)) ||
        !safeName(filename) || QFileInfo(filename).suffix().toLower() != QFileInfo(previewEdit_.output).suffix()) {
        append(tr("Could not prepare the edited file."));
        return false;
    }
    std::uint64_t bytes = 0;
    if (!mf::upload::stage(QFile::encodeName(previewRam_->path()).toStdString(),
                           QFile::encodeName(QFileInfo(previewEdit_.output).fileName()).toStdString(),
                           QFile::encodeName(cache_->path()).toStdString(), bytes)) {
        append(tr("Could not prepare the edited file."));
        return false;
    }
    if (!prepareProgress(bytes)) {
        if (!clearUploadSnapshot()) stop(tr("Could not clear private edit staging."));
        else append(tr("Cannot prepare transfer progress storage."));
        return false;
    }
    QByteArray frame = newVersion ? "EDIT-PUT " + key.toLatin1() + ' ' + key.toLatin1() :
        "UPLOAD " + key.toLatin1();
    frame += ' ' + filename.toUtf8().toHex() + ' ' + QByteArray::number(qulonglong(bytes)) + '\n';
    previewEditUpload_ = ticket;
    transferName_ = filename;
    transferSource_.clear();
    status_ = newVersion ? tr("Uploading the edited version…") : tr("Uploading…");
    send(frame, UploadReply, 630000);
    return expected_ == UploadReply;
}

QUrl LiveAccount::sailfishPdfViewer(const QUrl& source) const
{
#ifdef STORAGEM_STORE
    Q_UNUSED(source)
    return {};
#else
    if (!previewRam_ || !source.isLocalFile() || source != nativePreviewSource_ ||
        QFileInfo(source.toLocalFile()).suffix() != "pdf" || screenOff_ || touchLocked_ || !foreground()) return {};
    const QDir imports(QLibraryInfo::location(QLibraryInfo::Qml2ImportsPath));
    const auto path = imports.filePath(QStringLiteral("Sailfish/Office/PDFDocumentPage.qml"));
    return QFileInfo(path).isReadable() ? QUrl::fromLocalFile(path) : QUrl();
#endif
}

bool LiveAccount::openStagedPreview(int ticket, const QString& name)
{
    if (!previewRam_ || !ticket || ticket != previewTicket_ || !nativePreviewSource_.isLocalFile() ||
        !foreground() || screenOff_ || touchLocked_) return false;
    const QFileInfo source(nativePreviewSource_.toLocalFile());
    if (!source.isFile() || source.suffix() != QFileInfo(name).suffix().toLower() ||
        !openSystemPreview(source.filePath(), name, quint64(source.size()))) {
        append(tr("Could not prepare a private preview."));
        return false;
    }
    return true;
}

int LiveAccount::nextPreviewTicket()
{
    if (previewCounter_ == std::numeric_limits<int>::max()) previewCounter_ = 0;
    return previewTicket_ = ++previewCounter_;
}

QVariantMap LiveAccount::readOfficePreview(const QUrl& source) const
{
    if (!previewRam_ || !source.isLocalFile() || source != nativePreviewSource_ ||
        screenOff_ || touchLocked_ || !foreground()) return {};
    const auto path = source.toLocalFile();
    const QFileInfo file(path);
    if (file.suffix() == "csv") {
        QUrl image;
        QString text;
        if (readFilePreview(path, file.fileName(), quint64(file.size()), QDir(previewRam_->path()), image, text))
            return {{QStringLiteral("text"), text}};
        return {};
    }
    const auto preview = mf::readOfficePreview(path);
    if (preview.text.isEmpty() && preview.markup.isEmpty()) return {};
    QVariantList assets;
    for (int slot = 0; slot < preview.images.size(); ++slot) {
        QBuffer input;
        input.setData(preview.images.at(slot));
        input.open(QIODevice::ReadOnly);
        QImageReader reader(&input);
        reader.setDecideFormatFromContent(true);
        const auto size = reader.size();
        if (!size.isValid() || size.width() > 8192 || size.height() > 8192 ||
            qint64(size.width()) * size.height() > 12000000) continue;
        reader.setAutoTransform(true);
        if (size.width() > 800 || size.height() > 800)
            reader.setScaledSize(size.scaled(800, 800, Qt::KeepAspectRatio));
        const auto image = reader.read();
        const auto target = QDir(previewRam_->path()).filePath(QStringLiteral("office-asset-%1.png").arg(slot));
        QSaveFile output(target);
        if (!image.isNull() && output.open(QIODevice::WriteOnly) && image.save(&output, "PNG") &&
            output.commit())
            assets.append(QVariantMap{{"slot", slot}, {"url", QUrl::fromLocalFile(target)}, {"width", image.width()}});
    }
    return {{QStringLiteral("text"), preview.text}, {QStringLiteral("table"), preview.table},
        {QStringLiteral("markup"), preview.markup}, {QStringLiteral("assets"), assets},
        {QStringLiteral("sheets"), preview.sheets}, {QStringLiteral("charts"), preview.charts},
        {QStringLiteral("truncated"), preview.truncated}};
}

bool LiveAccount::previewOffline(const QString& id, const QString& file)
{
    return openOfflinePreview(id, file, false);
}

void LiveAccount::openWithOffline(const QString& id, const QString& file)
{
    openOfflinePreview(id, file, true);
}

bool LiveAccount::openOfflinePreview(const QString& id, const QString& file, bool openWith)
{
    if (!offlineReady() || syncing() || !foreground() || screenOff_ || touchLocked_) return false;
    const auto copy=offline_.copy(id);
    const auto entry = std::find_if(copy.files.begin(), copy.files.end(), [&](const OfflineVault::File& item) {
        return QString::fromLatin1(item.object) == file;
    });
    if (entry == copy.files.end()) return false;
    const auto expectedBytes = entry->bytes;
    if (openWith && expectedBytes > mf::download::maxBytes) {
        exportOfflineFile(id, file, false, true);
        return true;
    }
    if (!openWith && !canPreviewLocalFile(entry->path.last(), expectedBytes)) return false;
    auto ram = privateRamDirectory();
    if (!ram) {
        append(tr("Private RAM storage is unavailable."));
        return false;
    }
    if (QStorageInfo(ram->path()).bytesAvailable() < qint64(expectedBytes + 8*1024*1024)) {
        append(tr("Not enough private preview space."));
        return false;
    }
    QString name;
    quint64 bytes = 0;
    const QDir directory(ram->path());
    const auto source = directory.filePath(QStringLiteral("decrypted"));
    if (!offline_.decrypt(id, file, source, name, bytes)) {
        append(tr("Could not authenticate the offline copy."));
        return false;
    }

    if (openWith) {
        const bool opened = openSystemPreview(source, name, bytes);
        if (!opened) append(tr("Could not prepare a private preview."));
        return opened;
    }
    QString text;
    QUrl url;
    const auto suffix=QFileInfo(name).suffix().toLower();
    const auto kind=nativePreviewKind(suffix);
    const auto document=kind.isEmpty()?QUrl():stageNativePreview(source,suffix,bytes,directory);
    if (document.isEmpty() && !readFilePreview(source, name, bytes, directory, url, text)) {
        append(tr("Preview unavailable"));
        return false;
    }
    const auto photo = !url.isEmpty() ? stagePhotoOriginal(source, suffix, directory) : QUrl();
    if (document.isEmpty() && photo.isEmpty() && !QFile::remove(source)) {
        append(tr("Could not clear private preview staging."));
        return false;
    }
    clearFilePreview();
    const int ticket = nextPreviewTicket();
    nativePreviewSource_=document;
    if (!document.isEmpty() || !url.isEmpty()) previewRam_ = std::move(ram);
    setPreviewEdit(photo, name, copy.localEdit ? QString() : entry->id, offline_.account());
    if (document.isEmpty()) emit filePreviewReady(url, text, name, id, file, ticket);
    else emit nativePreviewReady(document,kind,name,id,file,ticket);
    return true;
}

bool LiveAccount::canPreview(const QVariantMap& entry) const
{
    if (!entry.value(QStringLiteral("canDownload")).toBool()) return false;
    const auto bytes = entry.value(QStringLiteral("bytes")).toULongLong();
    if (bytes > mf::download::maxBytes) return canStream(entry);
    return canPreviewLocalFile(entry.value(QStringLiteral("name")).toString(), bytes);
}

bool LiveAccount::canAddToAlbum(const QVariantMap& entry) const
{
    if(entry.value("directory").toBool())return false;
    if(mf::views::mediaCollection(viewMode_.toStdString()))return true;
    const auto suffix=QFileInfo(entry.value("name").toString()).suffix().toLower();
    return previewImage(suffix)||nativePreviewKind(suffix)=="video";
}

bool LiveAccount::canPreviewImage(const QVariantMap& entry) const
{
    const auto suffix=QFileInfo(entry.value("name").toString()).suffix().toLower();
    const auto bytes=entry.value("bytes").toULongLong();
    return bytes && bytes<=mf::download::maxBytes && previewImage(suffix) &&
        (entry.value("canDownload").toBool() || entry.value("previewable").toBool());
}

void LiveAccount::previewCloud(const QString& id)
{
    previewCloudFor(id, 0, false);
}

void LiveAccount::openWithCloud(const QString& id)
{
    previewCloudFor(id, 0, true);
}

void LiveAccount::previewNextPhoto(const QString& id, int ticket)
{
    if (ticket && ticket == previewTicket_) previewCloudFor(id, ticket, false);
}

void LiveAccount::previewCloudFor(const QString& id, int owner, bool openWith)
{
    if (!active() || busy() || viewMode_ == QStringLiteral("RUBBISH")) return;
    if(prefs_.wifiTransfers()&&!wifiAvailable()){append(tr("Connect to Wi-Fi to download this preview."));return;}
    for (const auto& value : browserEntries_) {
        const auto entry = value.toMap();
        if (entry.value(QStringLiteral("id")).toString() != id ||
            (openWith ? !entry.value("canDownload").toBool() : !canPreview(entry))) continue;
        const auto bytes=entry.value(QStringLiteral("bytes")).toULongLong();
        const auto free=cache_ ? QStorageInfo(cache_->path()).bytesAvailable() : 0;
        if (bytes > mf::download::maxBytes || free < qint64(bytes + 8*1024*1024)) {
            if (openWith && bytes > mf::download::maxBytes) openFile(id);
            else if (!openWith && canStream(entry)) streamCloud(id);
            else append(tr("Not enough private preview space."));
            return;
        }
        previewNode_=id;
        previewOwner_=owner;
        openWithAfterDownload_ = openWith;
        previewAfterDownload_ = true;
        if (!downloadItem(entry, false)) {
            previewAfterDownload_ = false;
            openWithAfterDownload_ = false;
            previewNode_.clear();
            append(tr("Could not prepare a private preview."));
        }
        return;
    }
}

void LiveAccount::finishCloudPreview(bool complete, bool cancelled)
{
    previewAfterDownload_ = false;
    const auto id=previewNode_;
    const int owner = previewOwner_;
    const bool openWith = openWithAfterDownload_;
    previewOwner_ = 0;
    openWithAfterDownload_ = false;
    previewNode_.clear();
    const QString name = downloadName_;
    const quint64 bytes = downloadBytes_;
    downloadName_.clear();
    downloadBytes_ = 0;
    transferName_.clear();
    if (!complete || !cache_) {
        append(cancelled ? tr("Preview cancelled.") : tr("Could not download the preview."));
        return;
    }
    const auto source = QDir(cache_->path()).filePath(QString::fromLatin1(mf::download::payload));
    if (id.isEmpty() || (owner && owner != previewTicket_) || !foreground() || screenOff_ || touchLocked_) {
        if (!QFile::remove(source)) stop(tr("Could not remove the private preview staging file."));
        else emit changed();
        return;
    }
    if (openWith) {
        const bool opened = openSystemPreview(source, name, bytes);
        if (!QFile::remove(source)) stop(tr("Could not remove the private preview staging file."));
        else if (!opened) append(tr("Could not prepare a private preview."));
        else { status_.clear(); emit changed(); }
        return;
    }
    auto ram = privateRamDirectory();
    QUrl url;
    QString text;
    const auto suffix=QFileInfo(name).suffix().toLower();
    const auto kind=nativePreviewKind(suffix);
    const auto document=ram && !kind.isEmpty()?stageNativePreview(source,suffix,bytes,QDir(ram->path())):QUrl();
    const bool ready = !document.isEmpty() || (ram && readFilePreview(source, name, bytes, QDir(ram->path()), url, text));
    const auto photo = !url.isEmpty() ? stagePhotoOriginal(source, suffix, QDir(ram->path())) : QUrl();
    if (document.isEmpty() && photo.isEmpty() && !QFile::remove(source)) {
        stop(tr("Could not remove the private preview staging file."));
        return;
    }
    if (!ready) {
        append(tr("Preview unavailable"));
        return;
    }
    clearFilePreview();
    const int ticket = nextPreviewTicket();
    nativePreviewSource_=document;
    if (!document.isEmpty() || !url.isEmpty()) previewRam_ = std::move(ram);
    setPreviewEdit(photo, name, displayed(id) ? id : QString(), accountIdentity_);
    status_.clear();
    emit changed();
    if (active() && !screenOff_ && !touchLocked_) {
        if (document.isEmpty()) emit filePreviewReady(url, text, name, QString(), id, ticket);
        else emit nativePreviewReady(document,kind,name,QString(),id,ticket);
    }
}
