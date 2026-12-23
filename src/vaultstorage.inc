// Vault placement and ciphertext-only migration. Included by offlinevault.cpp.
namespace vault_storage {
constexpr quint64 stagingAllowance = 16ULL * 1024 * 1024;
const QString noLocation = QStringLiteral("-");
struct VaultLocation {
    QString token = noLocation;
    bool card = false;
    QString folder;
    VaultLocation() = default;
    VaultLocation(const QString& value, bool onCard, const QString& parent = {})
        : token(value), card(onCard), folder(parent) {}
    bool operator==(const VaultLocation& other) const { return token == other.token && card == other.card && folder == other.folder; }
};
struct VaultPath {
    QString path;
    QString volume;
    VaultPath() = default;
    VaultPath(const QString& directory, const QString& mount) : path(directory), volume(mount) {}
};

class VaultFd {
public:
    explicit VaultFd(int fd) : fd_(fd) {}
    ~VaultFd() { if (fd_ >= 0) close(fd_); }
    VaultFd(const VaultFd&) = delete;
    VaultFd& operator=(const VaultFd&) = delete;
    int get() const { return fd_; }
private:
    int fd_;
};

QString vaultBase()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString locationFile(const QString& base, const QString& slot)
{
    return QDir(base).filePath(QStringLiteral("offline-location-") + slot);
}

bool decodeLocation(const QJsonValue& value, VaultLocation& location)
{
    const auto object = value.toObject();
    const auto token = object.value("token").toString(noLocation);
    const auto card = object.value("card");
    if (!card.isBool() || (token.isEmpty() ? card.toBool() :
        !QRegularExpression("^[0-9a-f]{32}$").match(token).hasMatch())) return false;
    const auto storedFolder = object.value("folder");
    if (!storedFolder.isUndefined() && !storedFolder.isString()) return false;
    const auto folder = storedFolder.toString();
    if (!folder.isEmpty() && (token.isEmpty() || folder.size() > 4096 ||
        QDir::cleanPath(folder) != folder || QDir::isAbsolutePath(folder) == card.toBool() ||
        folder.split(QLatin1Char('/')).contains(QStringLiteral("..")))) return false;
    location = VaultLocation(token, card.toBool(), folder);
    return true;
}

bool readLocation(const QString& base, const QString& slot, VaultLocation& active, VaultLocation& leftover)
{
    active = VaultLocation(QString(), false);
    leftover = VaultLocation();
    const auto path = QFile::encodeName(locationFile(base, slot));
    const VaultFd fd(open(path.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    if (fd.get() < 0) return errno == ENOENT;
    struct stat st{};
    QFile file;
    if (fstat(fd.get(), &st) || !S_ISREG(st.st_mode) || st.st_uid != geteuid() ||
        (st.st_mode & 0077) || st.st_nlink != 1 || st.st_size > 32768 ||
        !file.open(fd.get(), QIODevice::ReadOnly)) return false;
    const auto object = QJsonDocument::fromJson(file.read(32769)).object();
    if (!decodeLocation(object.value("active"), active)) return false;
    return !object.contains("leftover") || decodeLocation(object.value("leftover"), leftover);
}

bool writeLocation(const QString& base, const QString& slot,
                   const VaultLocation& active, const VaultLocation& leftover)
{
    const auto encodeLocation = [](const VaultLocation& where) {
        QJsonObject object{{"token", where.token}, {"card", where.card}};
        if (!where.folder.isEmpty()) object.insert("folder", where.folder);
        return object;
    };
    QJsonObject data{{"active", encodeLocation(active)}};
    if (leftover.token != noLocation) data.insert("leftover", encodeLocation(leftover));
    const auto bytes = QJsonDocument(data).toJson(QJsonDocument::Compact);
    if (bytes.size() > 32768) return false;
    QSaveFile out(locationFile(base, slot));
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly) || !out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
        out.write(bytes) != bytes.size() || !out.flush() || fsync(out.handle()) || !out.commit()) return false;

    // A rename can already be visible if the directory sync fails. Retain the
    // old ciphertext in that case. A later successful journal write can retire it.
    const VaultFd dir(open(QFile::encodeName(base).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    return dir.get() >= 0 && !fsync(dir.get());
}

QString vaultDirectoryName(const QString& slot, const VaultLocation& location)
{
    // Existing card descriptors locate vaults by this stable directory prefix.
    if (location.card) return QStringLiteral(".drivefish-for-mega-vault-") + location.token;
    const auto name = QStringLiteral("offline-") + slot;
    return location.token.isEmpty() ? name : name + QLatin1Char('-') + location.token;
}

VaultPath locateVault(const QString& base, const QString& slot, const VaultLocation& location)
{
    const auto name = vaultDirectoryName(slot, location);
    if (!location.card) {
        const auto root = location.folder.isEmpty() ? base : location.folder;
        if (!location.folder.isEmpty() && !deviceFolders::publicPath(root)) return {};
        return {QDir(root).filePath(name), QString()};
    }
    VaultPath match;
    for (const auto& volume : OfflineVault::removableVolumes()) {
        const auto root = location.folder.isEmpty() ? volume : QDir(volume).filePath(location.folder);
        if (!deviceFolders::publicPath(root) || deviceFolders::cardMount(root) != volume) continue;
        const auto path = QDir(root).filePath(name);
        const QFileInfo info(path);
        if (info.isSymLink() || !info.isDir()) continue;
        if (!match.path.isEmpty()) return {};
        match = VaultPath(path, volume);
    }
    return match;
}

bool encryptedVaultName(const QString& name)
{
    if (name == QLatin1String("catalog")) return true;
    if (name.endsWith(QLatin1String(".mfv"))) return validObject(name.left(name.size() - 4).toLatin1());
    return name.startsWith(QLatin1String("upload-")) && name.endsWith(QLatin1String(".checkpoint")) &&
        validObject(name.mid(7, name.size() - 18).toLatin1());
}

bool tidyVault(const QString& base, const QString& slot, const VaultLocation& where, bool allowMissingCard=true)
{
    const auto location = locateVault(base, slot, where);
    if (location.path.isEmpty()) return allowMissingCard && where.card;
    const auto path = QFile::encodeName(location.path);
    const VaultFd directory(open(path.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    if (directory.get() < 0) return errno == ENOENT;
    if (!where.card && !mf::download::privateDirectory(directory.get())) return false;
    const int iteratorFd = dup(directory.get());
    if (iteratorFd < 0) return false;
    DIR* entries = fdopendir(iteratorFd);
    if (!entries) { close(iteratorFd); return false; }
    bool clean = true;
    for (;;) {
        errno = 0;
        const auto* entry = readdir(entries);
        if (!entry) { clean = clean && !errno; break; }
        if (!encryptedVaultName(QFile::decodeName(entry->d_name))) continue;
        if (unlinkat(directory.get(), entry->d_name, 0) && errno != ENOENT) clean = false;
    }
    closedir(entries);
    if (!clean || fsync(directory.get())) return false;
    struct stat original{}, current{};
    if (fstat(directory.get(), &original) || lstat(path.constData(), &current) ||
        original.st_dev != current.st_dev || original.st_ino != current.st_ino) return false;
    if (!rmdir(path.constData())) return true;
    return errno == ENOENT || errno == ENOTEMPTY;
}

quint64 fdFreeBytes(int fd)
{
    struct statvfs fs{};
    if (fstatvfs(fd, &fs) || (fs.f_flag & ST_RDONLY)) return 0;
    return quint64(fs.f_bavail) * fs.f_frsize;
}

bool copyCiphertext(int from, int to, const QByteArray& name, quint64 reserve,
                    const std::atomic<bool>& cancel)
{
    const VaultFd in(openat(from, name.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    struct stat st{};
    if (in.get() < 0 || fstat(in.get(), &st) || !S_ISREG(st.st_mode) || st.st_nlink != 1 ||
        st.st_size <= 0 || quint64(st.st_size) > OfflineVault::maxFileBytes + stagingAllowance) return false;
    if (fdFreeBytes(to) < reserve + quint64(st.st_size)) return false;
    const VaultFd out(openat(to, name.constData(), O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600));
    if (out.get() < 0) return false;

    QByteArray source(256 * 1024, Qt::Uninitialized), checked(source.size(), Qt::Uninitialized);
    for (qint64 position = 0; position < st.st_size;) {
        if (cancel || fdFreeBytes(to) < reserve) return false;
        const auto count = size_t(qMin(qint64(source.size()), st.st_size - position));
        if (pread(in.get(), source.data(), count, position) != ssize_t(count) ||
            pwrite(out.get(), source.constData(), count, position) != ssize_t(count)) return false;
        position += qint64(count);
    }
    if (fsync(out.get()) || fdFreeBytes(to) < reserve) return false;
    for (qint64 position = 0; position < st.st_size;) {
        if (cancel) return false;
        const auto count = size_t(qMin(qint64(source.size()), st.st_size - position));
        if (pread(in.get(), source.data(), count, position) != ssize_t(count) ||
            pread(out.get(), checked.data(), count, position) != ssize_t(count) ||
            std::memcmp(source.constData(), checked.constData(), count)) return false;
        position += qint64(count);
    }
    return true;
}

bool copyVault(const VaultPath& source, const VaultPath& destination, quint64 device, quint64 inode,
               const QStringList& files, quint64 reserve, std::atomic<bool>& cancel)
{
    const VaultFd from(open(QFile::encodeName(source.path).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    const auto root = QFileInfo(destination.path).absolutePath();
    const VaultFd parent(open(QFile::encodeName(root).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    struct stat st{};
    if (from.get() < 0 || parent.get() < 0 || fstat(from.get(), &st) ||
        quint64(st.st_dev) != device || quint64(st.st_ino) != inode || cancel) return false;
    if (!destination.volume.isEmpty() && deviceFolders::cardMount(root) != destination.volume) return false;
    const auto name = QFile::encodeName(QFileInfo(destination.path).fileName());
    if (fdFreeBytes(parent.get()) < reserve || mkdirat(parent.get(), name.constData(), 0700)) return false;
    const VaultFd to(openat(parent.get(), name.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    if (to.get() < 0) return false;
    for (const auto& file : files) {
        if (!copyCiphertext(from.get(), to.get(), QFile::encodeName(file), reserve, cancel)) return false;
    }
    return !cancel && !fsync(to.get()) && !fsync(parent.get());
}
}

using namespace vault_storage;

bool OfflineVault::purgeProfileCopies(const QString& slot, bool checkOnly)
{
    static const QRegularExpression profileId(QStringLiteral("^[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12}$"));
    const auto base = vaultBase();
    if (base.isEmpty() || !profileId.match(slot).hasMatch()) return false;
    VaultLocation active, leftover;
    if (!readLocation(base, slot, active, leftover) || active == leftover) return false;

    const auto reachable = [&](const VaultLocation& where) {
        const auto path = locateVault(base, slot, where).path;
        // A missing card or an ambiguous location cannot authorise deletion.
        // On internal storage a missing profile directory is already clean.
        return !path.isEmpty();
    };
    const bool hasLeftover = leftover.token != noLocation;
    if (!reachable(active) || (hasLeftover && !reachable(leftover))) return false;
    if (checkOnly) return true;
    if (!tidyVault(base, slot, active, false) || (hasLeftover && !tidyVault(base, slot, leftover, false))) return false;

    const auto descriptor = QFile::encodeName(locationFile(base, slot));
    return !unlink(descriptor.constData()) || errno == ENOENT;
}


struct OfflineVault::Move {
    VaultLocation original, destination;
    VaultPath target;
    std::atomic<bool> cancel{false};
    std::future<bool> result;
};

QStringList OfflineVault::removableVolumes()
{
    const auto user = QFileInfo(QDir::homePath()).fileName();
    if (user.isEmpty()) return {};
    const auto root = QStringLiteral("/run/media/") + user + QLatin1Char('/');
    QStringList volumes;
    for (const auto& storage : QStorageInfo::mountedVolumes()) {
        const auto path = storage.rootPath();
        if (storage.isValid() && storage.isReady() && !storage.isReadOnly() &&
            path.startsWith(root) && !path.mid(root.size()).contains(QLatin1Char('/')) &&
            QFileInfo(path).canonicalFilePath() == path) volumes.append(path);
    }
    return volumes;
}

quint64 OfflineVault::volumeFreeBytes(const QString& volume)
{
    const QStorageInfo storage(volume.isEmpty() ? vaultBase() : volume);
    return storage.isValid() && storage.isReady() && !storage.isReadOnly() ?
        quint64(qMax(qint64(0), storage.bytesAvailable())) : 0;
}

bool OfflineVault::storagePresent() const
{
    if (directory_.isEmpty()) return false;
    struct stat st{};
    return !lstat(QFile::encodeName(directory_).constData(), &st) && S_ISDIR(st.st_mode) &&
        quint64(st.st_dev) == device_ && quint64(st.st_ino) == inode_;
}

bool OfflineVault::ready() const
{
    return !key_.isEmpty() && !move_ && storagePresent();
}

quint64 OfflineVault::moveCapacity(const QString& volume) const
{
    if (volume == storageFolder_) return writableBytes();
    if (!volume.isEmpty() && (!deviceFolders::publicPath(volume) || !QFileInfo(volume).isDir())) return 0;
    const auto free = volumeFreeBytes(volume);
    const auto reserve = freeSpaceReserve_ + stagingAllowance;
    return free > reserve ? free - reserve : 0;
}

bool OfflineVault::startMove(const QString& volume)
{
    if (!ready() || volume == storageFolder_ || account_.isEmpty() ||
        (!volume.isEmpty() && (volume.size() > 4096 || !deviceFolders::publicPath(volume) ||
        !QFileInfo(volume).isDir() || !QFileInfo(volume).isWritable()))) return false;
    const auto mount = deviceFolders::cardMount(volume);
    if (!mount.isEmpty() && !removableVolumes().contains(mount)) return false;
    const auto base = vaultBase();
    VaultLocation active, leftover;
    if (!readLocation(base, slot_, active, leftover) ||
        (leftover.token != noLocation && (leftover == active || !tidyVault(base, slot_, leftover)))) return false;
    const VaultPath source(directory_, volume_);
    if (locateVault(base, slot_, active).path != source.path || !syncCatalog()) return false;

    QStringList files{QStringLiteral("catalog")};
    for (const auto& copy : copies_)
        for (const auto& file : copy.files) files.append(QString::fromLatin1(file.object) + QStringLiteral(".mfv"));
    const auto existing = QDir(source.path).entryList(QStringList{QStringLiteral("upload-*.checkpoint")}, QDir::Files);
    for (const auto& file : existing)
        if (encryptedVaultName(file)) files.append(file);
    quint64 total = 0;
    for (const auto& file : files) {
        const QFileInfo info(QDir(source.path).filePath(file));
        if (!info.isFile() || info.isSymLink() || info.size() <= 0 ||
            quint64(info.size()) > maxFileBytes + stagingAllowance) return false;
        total += quint64(info.size());
    }
    if (total > moveCapacity(volume)) return false;

    std::unique_ptr<Move> job(new Move);
    job->original = active;
    const auto relative = mount.isEmpty() ? volume : volume.mid(mount.size() + 1);
    job->destination = VaultLocation(QString::fromLatin1(QUuid::createUuid().toRfc4122().toHex()), !mount.isEmpty(), relative);
    job->target = VaultPath(QDir(volume.isEmpty() ? base : volume)
                           .filePath(vaultDirectoryName(slot_, job->destination)), mount);
    if (!writeLocation(base, slot_, active, job->destination)) return false;
    const auto target = job->target;
    const auto device = device_, inode = inode_, reserve = freeSpaceReserve_ + stagingAllowance;
    auto* cancel = &job->cancel;
    try {
        job->result = std::async(std::launch::async, [source, target, device, inode, files, reserve, cancel] {
            return copyVault(source, target, device, inode, files, reserve, *cancel);
        });
    } catch (const std::system_error&) {
        writeLocation(base, slot_, active, {});
        return false;
    }
    move_ = std::move(job);
    return true;
}

OfflineVault::MoveResult OfflineVault::finishMove()
{
    if (!move_) return MoveResult::Failed;
    if (move_->result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return MoveResult::Running;
    auto job = std::move(move_);
    const auto base = vaultBase();
    bool copied = false;
    try { copied = job->result.get(); } catch (const std::exception&) {}
    struct stat st{};
    const auto path = QFile::encodeName(job->target.path);
    if (!copied || !storagePresent() || locateVault(base, slot_, job->destination).path != job->target.path ||
        lstat(path.constData(), &st) || !S_ISDIR(st.st_mode)) {
        if (tidyVault(base, slot_, job->destination)) writeLocation(base, slot_, job->original, {});
        return MoveResult::Failed;
    }
    if (!writeLocation(base, slot_, job->destination, job->original)) {
        VaultLocation active, leftover;
        if (readLocation(base, slot_, active, leftover) && active == job->original) {
            if (tidyVault(base, slot_, job->destination)) writeLocation(base, slot_, active, {});
            return MoveResult::Failed;
        }
        // The new pointer may already have been renamed. Keep both copies and
        // reopen using the journal before accepting any further writes.
        lock();
        return MoveResult::Failed;
    } else if (tidyVault(base, slot_, job->original)) {
        writeLocation(base, slot_, job->destination, {});
    }
    directory_ = job->target.path;
    volume_ = job->target.volume;
    storageFolder_ = job->destination.folder.isEmpty() ? volume_ : QFileInfo(directory_).absolutePath();
    device_ = quint64(st.st_dev);
    inode_ = quint64(st.st_ino);
    return MoveResult::Moved;
}

void OfflineVault::cancelMove()
{
    if (!move_) return;
    move_->cancel = true;
    move_->result.wait();
    const auto base = vaultBase();
    if (tidyVault(base, slot_, move_->destination)) writeLocation(base, slot_, move_->original, {});
    move_.reset();
}
