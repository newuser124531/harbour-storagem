// Optional SDK node database, stored under the app's private data directory.
namespace {
constexpr std::size_t nodeCacheHeaderSize = 128;
constexpr qint64 nodeCacheLimit = 16 * 1024 * 1024;
const auto nodeCacheStage = QStringLiteral("resume-node-cache");

QString nodeCachePath(const QString& slot, bool create)
{
    static const QRegularExpression profile(QStringLiteral("^[a-f0-9]{8}(-[a-f0-9]{4}){3}-[a-f0-9]{12}$"));
    const auto root = vaultBase();
    if (root.isEmpty() || !profile.match(slot).hasMatch()) return {};
    const auto dir = QDir(root).filePath(QStringLiteral("node-cache-v1"));
    if (create && mkdir(QFile::encodeName(dir).constData(), 0700) && errno != EEXIST) return {};
    return safePrivateDirectory(dir) ? QDir(dir).filePath(slot + QStringLiteral(".mfv")) : QString();
}

bool nodeCacheInRam(const QString& path)
{
    struct statfs fs{};
    return safePrivateDirectory(path) &&
        !statfs(QFile::encodeName(path).constData(), &fs) && fs.f_type == TMPFS_MAGIC;
}

bool nodeCacheName(const QString& name)
{
    static const QRegularExpression pattern(QStringLiteral("^megaclient_statecache[0-9]{1,4}_[A-Za-z0-9_-]{1,96}\\.db$"));
    return pattern.match(name).hasMatch();
}

std::unique_ptr<sqlite3, decltype(&sqlite3_close)> openNodeDatabase(const QString& path, int flags)
{
    sqlite3* db = nullptr;
    const int result = sqlite3_open_v2(QFile::encodeName(path).constData(), &db,
                                      flags | SQLITE_OPEN_NOFOLLOW, nullptr);
    if (result != SQLITE_OK) {
        sqlite3_close(db);
        db = nullptr;
    }
    return {db, &sqlite3_close};
}

int nodeDatabaseInt(sqlite3* db, const char* query)
{
    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(db, query, -1, &statement, nullptr) != SQLITE_OK) return 0;
    const int value = sqlite3_step(statement) == SQLITE_ROW ? sqlite3_column_int(statement, 0) : 0;
    sqlite3_finalize(statement);
    return value;
}

// SQLite uses WAL. Copy only an online backup so the main database and its
// concurrently updated journal never have to be copied as separate files.
bool snapshotNodes(const QString& source, const QString& destination)
{
    auto from = openNodeDatabase(source, SQLITE_OPEN_READONLY);
    auto to = openNodeDatabase(destination, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    if (!from || !to) return false;
    const int pageSize = nodeDatabaseInt(from.get(), "PRAGMA page_size");
    const int pageCount = nodeDatabaseInt(from.get(), "PRAGMA page_count");
    if (pageSize <= 0 || pageCount <= 0 || qint64(pageSize) * pageCount > nodeCacheLimit ||
        sqlite3_exec(to.get(), "PRAGMA temp_store=MEMORY", nullptr, nullptr, nullptr) != SQLITE_OK)
        return false;
    auto* backup = sqlite3_backup_init(to.get(), "main", from.get(), "main");
    if (!backup) return false;
    QElapsedTimer timer;
    timer.start();
    int result;
    do {
        result = sqlite3_backup_step(backup, 32);
    } while (result == SQLITE_OK && timer.elapsed() < 300 &&
             qint64(sqlite3_backup_pagecount(backup)) * pageSize <= nodeCacheLimit);
    const bool withinLimit = qint64(sqlite3_backup_pagecount(backup)) * pageSize <= nodeCacheLimit;
    const int finalResult = sqlite3_backup_finish(backup);
    return withinLimit && result == SQLITE_DONE && finalResult == SQLITE_OK &&
        sqlite3_exec(to.get(), "PRAGMA journal_mode=DELETE", nullptr, nullptr, nullptr) == SQLITE_OK;
}

class NodeCacheSink final : public mf::vault::Sink {
public:
    explicit NodeCacheSink(const QString& path) : path_(path) {}

    bool write(const unsigned char* data, std::size_t size) override
    {
        if (!file_) {
            if (size <= nodeCacheHeaderSize) return false;
            const QByteArray header(reinterpret_cast<const char*>(data), int(nodeCacheHeaderSize));
            const int end = header.indexOf('\0');
            if (end <= 0 || header.mid(end) != QByteArray(int(nodeCacheHeaderSize) - end, '\0'))
                return false;
            const auto name = QString::fromLatin1(header.left(end));
            if (!nodeCacheName(name)) return false;
            file_.reset(new FileSink(QDir(path_).filePath(name)));
            data += nodeCacheHeaderSize;
            size -= nodeCacheHeaderSize;
        }
        return file_->write(data, size);
    }

    bool commit() override { return file_ && file_->commit(); }
    void abort() noexcept override { if (file_) file_->abort(); }

private:
    const QString path_;
    std::unique_ptr<FileSink> file_;
};
}

bool OfflineVault::restoreNodeCache(const QString& ram, const QByteArray& context) const
{
    if (!ready() || account_.isEmpty() || context.size() != int(Id{}.size()) || !nodeCacheInRam(ram)) return false;
    const auto path = nodeCachePath(slot_, false);
    const QFileInfo info(path);
    if (path.isEmpty() || info.isSymLink() || !info.isFile() ||
        info.ownerId() != geteuid() || (info.permissions() & (QFile::ReadGroup | QFile::WriteGroup |
        QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther)) ||
        info.size() > nodeCacheLimit + 65536) return false;
    const auto age = info.lastModified().secsTo(QDateTime::currentDateTime());
    if (age < 0 || age > 7 * 24 * 60 * 60) {
        QFile::remove(path);
        return false;
    }
    const auto stage = QDir(ram).filePath(nodeCacheStage);
    if (mkdir(QFile::encodeName(stage).constData(), 0700)) return false;
    std::ifstream input(QFile::encodeName(path).constData(), std::ios::binary);
    NodeCacheSink sink(stage);
    auto key = keyBytes(key_);
    const auto result = mf::vault::open(input, sink, key, objectBytes(context),
                                        nodeCacheLimit + nodeCacheHeaderSize);
    sodium_memzero(key.data(), key.size());
    if (result == Result::Complete) return true;
    QDir(stage).removeRecursively();
    QFile::remove(path);
    return false;
}

bool OfflineVault::saveNodeCache(const QString& ram, const QByteArray& context) const
{
    if (!ready() || account_.isEmpty() || context.size() != int(Id{}.size()) || !nodeCacheInRam(ram)) return false;
    const QDir sdk(QDir(ram).filePath(QStringLiteral("sdk-1")));
    if (!nodeCacheInRam(sdk.path())) return false;
    QFileInfo source;
    for (const auto& entry : sdk.entryInfoList(QDir::Files | QDir::NoSymLinks)) {
        if (!nodeCacheName(entry.fileName())) continue;
        // The SDK gives its status and transfer databases the same filename prefix.
        // Only the file-tree database has a nodes table.
        auto database = openNodeDatabase(entry.filePath(), SQLITE_OPEN_READONLY);
        if (!database || !nodeDatabaseInt(database.get(),
            "SELECT EXISTS(SELECT 1 FROM sqlite_master WHERE type='table' AND name='nodes')")) continue;
        if (source.exists()) return false;
        source = entry;
    }
    if (!source.exists() || source.size() < 512 || source.size() > nodeCacheLimit) return false;
    const auto path = nodeCachePath(slot_, true);
    if (path.isEmpty() || QStorageInfo(QFileInfo(path).absolutePath()).bytesAvailable() < 128 * 1024 * 1024)
        return false;
    QTemporaryDir temporary(QDir(ram).filePath(QStringLiteral("node-snapshot-XXXXXX")));
    if (!temporary.isValid() || !nodeCacheInRam(temporary.path())) return false;
    const auto snapshot = QDir(temporary.path()).filePath(QStringLiteral("snapshot.db"));
    if (!snapshotNodes(source.filePath(), snapshot)) return false;
    QFile database(snapshot);
    if (!database.open(QIODevice::ReadOnly) || database.size() < 512 || database.size() > nodeCacheLimit)
        return false;
    const auto permissions = QFile::ReadOwner | QFile::WriteOwner;
    if (!database.setPermissions(permissions)) return false;

    FileSink sink(path);
    auto key = keyBytes(key_);
    mf::vault::Sealer seal(sink, key, objectBytes(context), nodeCacheLimit + nodeCacheHeaderSize);
    sodium_memzero(key.data(), key.size());
    const auto name = source.fileName().toLatin1().leftJustified(int(nodeCacheHeaderSize), '\0');
    if (seal.append(reinterpret_cast<const unsigned char*>(name.constData()), std::size_t(name.size())) != Result::Complete)
        return false;
    std::array<char, mf::vault::chunk> buffer{};
    while (!database.atEnd()) {
        const auto bytes = database.read(buffer.data(), qint64(buffer.size()));
        const auto result = bytes > 0 ? seal.append(reinterpret_cast<const unsigned char*>(buffer.data()),
                                                    std::size_t(bytes)) : Result::InputError;
        sodium_memzero(buffer.data(), buffer.size());
        if (result != Result::Complete) return false;
    }
    return seal.finish() == Result::Complete;
}

void OfflineVault::discardNodeCache(const QString& slot)
{
    const auto path = nodeCachePath(slot, false);
    if (!path.isEmpty()) QFile::remove(path);
}
