#include "devicefolders.h"
#include "offlinevault.h"
#include "ramworkspace.h"
#include "../sdk/drive/download.h"
#include "../sdk/worker/file_requests.h"
#include "../sdk/worker/upload_checkpoint.h"
#include "../sdk/vault/envelope.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <sqlite3.h>
#include <linux/magic.h>
#include <sys/vfs.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUuid>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <dirent.h>
#include <future>
#include <sys/statvfs.h>
#include <fstream>
#include <limits>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using mf::vault::Id;
using mf::vault::Key;
using mf::vault::Result;
constexpr quint64 catalogLimit = 16 * 1024 * 1024;
constexpr int folderCopyLimit = 4 * 1024 * 1024;
constexpr quint64 maximumOfflineBytes = std::numeric_limits<qint64>::max();
const Id catalogId{{'M','e','g','a','F','i','s','h',' ','o','f','f','l','i','n','e',' ','c','a','t','a','l','o','g',' ','v','1'}};

Key keyBytes(const QByteArray& value)
{
    Key out{};
    std::copy_n(reinterpret_cast<const unsigned char*>(value.constData()), out.size(), out.begin());
    return out;
}

Id objectBytes(const QByteArray& value)
{
    Id out{};
    std::copy_n(reinterpret_cast<const unsigned char*>(value.constData()), out.size(), out.begin());
    return out;
}

bool validObject(const QByteArray& hex)
{
    return hex.size() == 64 && QByteArray::fromHex(hex).toHex() == hex;
}

bool validName(const QString& name)
{
    return mf::download::filename(QFile::encodeName(name).toStdString());
}

class FileSink final : public mf::vault::Sink {
public:
    explicit FileSink(const QString& path) : file_(path)
    {
        file_.setDirectWriteFallback(false);
        const QFileInfo info(path);
        if (!info.isSymLink() && (!info.exists() || info.isFile()) && file_.open(QIODevice::WriteOnly))
            file_.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }

    bool write(const unsigned char* data, std::size_t size) override
    {
        return file_.write(reinterpret_cast<const char*>(data), qint64(size)) == qint64(size);
    }

    bool commit() override { return file_.isOpen() && file_.commit(); }
    void abort() noexcept override { if (file_.isOpen()) file_.cancelWriting(); }
private:
    QSaveFile file_;
};

class EnvelopeWriter final : public OfflineVault::Writer {
public:
    EnvelopeWriter(const QString& path,const Key& key,const Id& id,const QByteArray& object,quint64 bytes):
        sink_(path),writer_(sink_,key,id,bytes),object_(object),remaining_(bytes){}
    bool ready()const{return writer_.status()==Result::Complete;}
    bool append(const QByteArray& data)override
    {
        const auto count=quint64(data.size());
        if(count>remaining_||writer_.append(reinterpret_cast<const unsigned char*>(data.constData()),
                                            std::size_t(count))!=Result::Complete)return false;
        remaining_-=count;
        return true;
    }
    bool finish(OfflineVault::File& file)override
    {
        if(remaining_||writer_.finish()!=Result::Complete)return false;
        file.object=object_;
        return true;
    }
private:
    FileSink sink_;
    mf::vault::Sealer writer_;
    const QByteArray object_;
    quint64 remaining_;
};

class CatalogSink final : public mf::vault::Sink {
public:
    bool write(const unsigned char* data, std::size_t size) override
    {
        bytes.append(reinterpret_cast<const char*>(data), int(size));
        return true;
    }
    bool commit() override { return true; }
    void abort() noexcept override { clear(); }
    ~CatalogSink() override { clear(); }
    QByteArray bytes;
private:
    void clear() { sodium_memzero(bytes.data(), std::size_t(bytes.size())); bytes.clear(); }
};

bool safePrivateDirectory(const QString& path)
{
    const auto native = QFile::encodeName(path);
    struct stat st{};
    return !lstat(native.constData(), &st) && S_ISDIR(st.st_mode) && st.st_uid == geteuid() &&
        (st.st_mode & 0777) == 0700;
}

QJsonObject encode(const OfflineVault::Copy& copy)
{
    QJsonArray files;
    for (const auto& f : copy.files) {
        files.append(QJsonObject{{"id", f.id}, {"path", QJsonArray::fromStringList(f.path)},
            {"bytes", QString::number(f.bytes)}, {"object", QString::fromLatin1(f.object)}});
    }
    return {{"id", copy.id}, {"parent", copy.parent}, {"name", copy.name}, {"folder", copy.folder},
        {"updated", QString::number(copy.updated)}, {"localEdit", copy.localEdit}, {"files", files}};
}

bool decode(const QJsonObject& value, OfflineVault::Copy& copy, quint64& remaining, QSet<QByteArray>& objects)
{
    copy.id = value.value("id").toString();
    copy.parent = value.value("parent").toString();
    copy.name = value.value("name").toString();
    copy.folder = value.value("folder").toBool();
    copy.localEdit = value.value("localEdit").toBool();
    copy.updated = value.value("updated").toString().toLongLong();
    if (!mf::drive::id(copy.id.toStdString()) || (copy.localEdit ? (copy.folder || !copy.parent.isEmpty() || !copy.id.startsWith("ed17")) :
        (!copy.folder && !mf::drive::id(copy.parent.toStdString()))) ||
        !validName(copy.name) || copy.updated <= 0 || !value.value("files").isArray()) return false;
    const auto files = value.value("files").toArray();
    if (files.size() > OfflineVault::maxEntries || (!copy.folder && files.size() != 1)) return false;

    for (const auto& item : files) {
        const auto row = item.toObject();
        OfflineVault::File file;
        file.id = row.value("id").toString();
        file.object = row.value("object").toString().toLatin1();
        bool ok = false;
        file.bytes = row.value("bytes").toString().toULongLong(&ok);
        if (!ok || file.bytes > OfflineVault::maxFileBytes || file.bytes > remaining ||
            !mf::drive::id(file.id.toStdString()) || !validObject(file.object) || objects.contains(file.object))
            return false;
        const auto path = row.value("path").toArray();
        if (path.isEmpty() || path.size() > 16) return false;
        for (const auto& piece : path) {
            if (!validName(piece.toString())) return false;
            file.path.append(piece.toString());
        }
        remaining -= file.bytes;
        objects.insert(file.object);
        copy.files.append(file);
    }
    return true;
}
}

QByteArray OfflineVault::newKey()
{
    if (!mf::vault::ready()) return QByteArray();
    Key key{};
    crypto_secretstream_xchacha20poly1305_keygen(key.data());
    QByteArray out(reinterpret_cast<const char*>(key.data()), int(key.size()));
    sodium_memzero(key.data(), key.size());
    return out;
}

#include "vaultstorage.inc"
#include "nodecache.inc"

OfflineVault::OfflineVault(quint64 freeSpaceReserve) : freeSpaceReserve_(freeSpaceReserve) {}

OfflineVault::~OfflineVault() { lock(); }

bool OfflineVault::unlock(const QString& slot, const QByteArray& key)
{
    lock();
    if (key.size() != int(Key{}.size()) || !mf::vault::ready() ||
        !QRegularExpression("^[a-f0-9-]{36}$").match(slot).hasMatch()) return false;

    const auto base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty() || !QDir().mkpath(base)) return false;
    VaultLocation active;
    VaultLocation leftover;
    if (!readLocation(base, slot, active, leftover)) return false;
    const auto opening = locateVault(base, slot, active);
    const auto path = opening.path;
    if (path.isEmpty()) {
        missingStorage_ = active.card || !active.folder.isEmpty();
        return false;
    }
    const auto native = QFile::encodeName(path);
    if (active.token.isEmpty() && mkdir(native.constData(), 0700) && errno != EEXIST) return false;
    struct stat identity{};
    if (lstat(native.constData(), &identity) || !S_ISDIR(identity.st_mode) ||
        (!active.card && !safePrivateDirectory(path))) return false;
    const auto catalog = QDir(path).filePath("catalog");
    const QFileInfo catalogInfo(catalog);
    if (catalogInfo.isSymLink() || (catalogInfo.exists() && !catalogInfo.isFile()) ||
        (!active.token.isEmpty() && !catalogInfo.exists())) return false;
    if (catalogInfo.exists()) {
        std::ifstream input(QFile::encodeName(catalog).constData(), std::ios::binary);
        CatalogSink sink;
        auto fixedKey = keyBytes(key);
        const auto result = mf::vault::open(input, sink, fixedKey, catalogId, catalogLimit);
        sodium_memzero(fixedKey.data(), fixedKey.size());
        if (result != Result::Complete) return false;
        const auto document = QJsonDocument::fromJson(sink.bytes).object();
        const auto list = document.value("copies").toArray();
        const auto account = document.value("account").toString();
        if (document.value("version").toInt() != 1 || account.isEmpty() || account.size() > 256 ||
            !document.value("copies").isArray() || list.size() > maxCopies) return false;
        const auto limitField=document.value("byteLimit");
        bool validLimit=limitField.isUndefined();
        const auto limit=limitField.isUndefined()?quota:limitField.toString().toULongLong(&validLimit);
        if(!validLimit||limit<quota||limit>maximumOfflineBytes)return false;
        quint64 remaining = limit;
        QSet<QByteArray> objects;
        QSet<QString> ids;
        QList<Copy> parsed;
        for (const auto& copyValue : list) {
            Copy item;
            if (!decode(copyValue.toObject(), item, remaining, objects) || ids.contains(item.id)) return false;
            ids.insert(item.id);
            parsed.append(item);
        }
        account_ = account;
        const auto rules = document.value("syncRules");
        if (!rules.isUndefined() && (!rules.isObject() || rules.toObject().size() > syncRuleLimit))
            return false;
        const auto batch = document.value("uploadBatch");
        if (!batch.isUndefined() && !batch.isObject()) return false;
        const auto queue = document.value("transferQueue");
        if (!queue.isUndefined() && (!queue.isArray() || queue.toArray().size() > queueLimit)) return false;
        const auto history = document.value("transferHistory");
        if (!history.isUndefined() && (!history.isArray() || history.toArray().size() > historyLimit)) return false;
        const auto requests=document.value("fileRequests");
        if(!requests.isUndefined()&&(!requests.isObject()||requests.toObject().size()>fileRequestLimit))
            return false;
        fileRequests_=requests.toObject();
        transferQueue_ = queue.toArray();
        transferReconnect_=!transferQueue_.isEmpty()&&document.value("transferReconnect").toBool();
        const auto deferred=document.value("deferredDownload").toObject();
        if (deferred.value("account").toString()==account_&&
            QJsonDocument(deferred).toJson(QJsonDocument::Compact).size()<=8192)
            deferredDownload_=deferred;
        const auto folderCopy=document.value("folderCopy").toObject();
        if(QJsonDocument(folderCopy).toJson(QJsonDocument::Compact).size()<=folderCopyLimit)
            folderCopy_=folderCopy;
        transferHistory_ = history.toArray();
        uploadBatch_ = batch.toObject();
        syncRules_ = rules.toObject();
        copies_ = parsed;
        byteLimit_=limit;
    }
    directory_ = path;
    volume_ = opening.volume;
    storageFolder_ = active.folder.isEmpty() ? volume_ : QFileInfo(path).absolutePath();
    device_ = quint64(identity.st_dev);
    inode_ = quint64(identity.st_ino);
    slot_ = slot;
    key_ = key;
    key_.detach();
    clearOrphans();
    if (leftover.token != noLocation && !(leftover == active) &&
        writeLocation(base, slot, active, leftover) && tidyVault(base, slot, leftover))
        writeLocation(base, slot, active, {});
    return true;
}

void OfflineVault::lock()
{
    cancelNodeCache();
    cancelMove();
    missingStorage_ = false;
    sodium_memzero(key_.data(), std::size_t(key_.size()));
    key_.clear();
    copies_.clear();
    syncRules_ = QJsonObject();
    fileRequests_ = QJsonObject();
    uploadBatch_ = QJsonObject();
    transferQueue_ = QJsonArray();
    transferReconnect_=false;
    deferredDownload_=QJsonObject();
    folderCopy_=QJsonObject();
    transferHistory_ = QJsonArray();
    byteLimit_=quota;
    account_.clear();
    directory_.clear();
    volume_.clear();
    storageFolder_.clear();
    slot_.clear();
}

bool OfflineVault::bind(const QString& account)
{
    if(!accepts(account))return false;
    return !account_.isEmpty()||save(account,copies_,syncRules_,uploadBatch_,transferQueue_,transferHistory_);
}

bool OfflineVault::accepts(const QString& account) const
{
    return ready() && !account.isEmpty() && account.size() <= 256 && (account_.isEmpty() || account == account_);
}

OfflineVault::Copy OfflineVault::copy(const QString& id) const
{
    for (const auto& item : copies_) if (item.id == id) return item;
    return Copy{};
}

QVariantList OfflineVault::copies() const
{
    QVariantList rows;
    for (const auto& item : copies_) {
        quint64 bytes=0;
        for(const auto& file:item.files)bytes+=file.bytes;
        rows.append(QVariantMap{{"id", item.id}, {"name", item.name}, {"folder", item.folder},
            {"count", item.files.size()}, {"bytes",QString::number(bytes)}, {"localEdit", item.localEdit},
            {"objectId", !item.folder && item.files.size()==1 ? QString::fromLatin1(item.files.first().object) : QString()},
            {"updated", QDateTime::fromMSecsSinceEpoch(item.updated)}});
    }
    return rows;
}

QVariantList OfflineVault::files(const QString& id) const
{
    QVariantList rows;
    for (const auto& file : copy(id).files)
        rows.append(QVariantMap{{"id", QString::fromLatin1(file.object)}, {"name", file.path.join(QLatin1Char('/'))},
                                {"path",file.path},{"bytes",QString::number(file.bytes)}});
    return rows;
}

quint64 OfflineVault::availableBytes(const QString& replacing) const
{
    quint64 left = byteLimit_;
    for (const auto& item : copies_) {
        if (item.id != replacing) for (const auto& file : item.files) left -= file.bytes;
    }
    return left;
}

quint64 OfflineVault::storageFreeBytes() const
{
    return storagePresent() ? volumeFreeBytes(directory_) : 0;
}

quint64 OfflineVault::writableBytes() const
{
    const auto available = storageFreeBytes();
    return available > freeSpaceReserve_ + stagingAllowance ?
           available - freeSpaceReserve_ - stagingAllowance : 0;
}

QString OfflineVault::filePath(const QByteArray& object) const
{
    return QDir(directory_).filePath(QString::fromLatin1(object) + QStringLiteral(".mfv"));
}

std::unique_ptr<OfflineVault::Writer> OfflineVault::beginStore(quint64 bytes)
{
    if (!ready() || bytes > maxFileBytes) return {};
    const auto writable = writableBytes();
    if (!writable || bytes > writable) return {};
    Id id{};
    randombytes_buf(id.data(), id.size());
    const QByteArray object = QByteArray(reinterpret_cast<const char*>(id.data()), int(id.size())).toHex();
    const auto destination = filePath(object);
    if (QFileInfo::exists(destination) || QFileInfo(destination).isSymLink()) return {};
    auto key = keyBytes(key_);
    std::unique_ptr<EnvelopeWriter> writer(new EnvelopeWriter(destination,key,id,object,bytes));
    sodium_memzero(key.data(), key.size());
    if(!writer->ready())return {};
    return std::unique_ptr<Writer>(writer.release());
}

bool OfflineVault::store(File& file,const QString& source)
{
    const QFileInfo info(source);
    if (!info.isFile() || info.isSymLink() || quint64(info.size()) != file.bytes) return false;
    QFile input(source);
    if(!input.open(QIODevice::ReadOnly))return false;
    auto writer=beginStore(file.bytes);
    if(!writer)return false;
    while(!input.atEnd()){
        auto data=input.read(256*1024);
        const bool ok=!data.isEmpty()&&writer->append(data);
        sodium_memzero(data.data(),std::size_t(data.size()));
        if(!ok)return false;
    }
    return writer->finish(file);
}

bool OfflineVault::commit(const QString& account, const Copy& copy)
{
    if (!accepts(account) || copy.id.isEmpty()) return false;
    QList<Copy> updated = copies_;
    for (int index = 0; index < updated.size(); ++index) {
        if (updated.at(index).id != copy.id) continue;
        updated.removeAt(index);
        break;
    }
    updated.prepend(copy);
    return save(account, updated, syncRules_, uploadBatch_, transferQueue_, transferHistory_);
}

bool OfflineVault::remove(const QString& id)
{
    if (!ready()) return false;
    QList<Copy> updated = copies_;
    for (int index = 0; index < updated.size(); ++index) {
        if (updated.at(index).id != id) continue;
        updated.removeAt(index);
        return save(account_, updated, syncRules_, uploadBatch_, transferQueue_, transferHistory_);
    }
    return false;
}

bool OfflineVault::setFileRequests(const QString& account,const QJsonObject& requests)
{
    if(!accepts(account)||requests.size()>fileRequestLimit)return false;
    const auto previous=fileRequests_;
    fileRequests_=requests;
    if(save(account,copies_,syncRules_,uploadBatch_,transferQueue_,transferHistory_))return true;
    fileRequests_=previous;
    return false;
}

bool OfflineVault::setSyncRules(const QString& account, const QJsonObject& rules)
{
    return accepts(account) && save(account, copies_, rules, uploadBatch_, transferQueue_, transferHistory_);
}

bool OfflineVault::setUploadBatch(const QString& account, const QJsonObject& batch)
{
    return accepts(account) && save(account, copies_, syncRules_, batch, transferQueue_, transferHistory_);
}

bool OfflineVault::setTransferQueue(const QString& account, const QJsonArray& jobs)
{
    return setTransfers(account, jobs, transferHistory_);
}

bool OfflineVault::setTransferReconnect(const QString& account, bool waiting)
{
    if (!accepts(account)) return false;
    waiting=waiting&&!transferQueue_.isEmpty();
    if (waiting==transferReconnect_) return true;
    const bool before=transferReconnect_;
    transferReconnect_=waiting;
    if (save(account,copies_,syncRules_,uploadBatch_,transferQueue_,transferHistory_)) return true;
    transferReconnect_=before;
    return false;
}

bool OfflineVault::setDeferredDownload(const QString& account, const QJsonObject& job)
{
    if (!accepts(account)||(!job.isEmpty()&&job.value("account").toString()!=account)||
        QJsonDocument(job).toJson(QJsonDocument::Compact).size()>8192) return false;
    if (job==deferredDownload_) return true;
    const auto before=deferredDownload_;
    deferredDownload_=job;
    if (save(account,copies_,syncRules_,uploadBatch_,transferQueue_,transferHistory_)) return true;
    deferredDownload_=before;
    return false;
}

bool OfflineVault::setFolderCopy(const QString& account,const QJsonObject& job)
{
    if(!accepts(account)||QJsonDocument(job).toJson(QJsonDocument::Compact).size()>folderCopyLimit)return false;
    if(job==folderCopy_)return true;
    const auto previous=folderCopy_;
    folderCopy_=job;
    if(save(account,copies_,syncRules_,uploadBatch_,transferQueue_,transferHistory_))return true;
    folderCopy_=previous;
    return false;
}

bool OfflineVault::syncCatalog()const
{
    if(!ready())return false;
    const auto path=QFile::encodeName(directory_);
    const int directory=open(path.constData(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(directory<0 || (volume_.isEmpty() && !mf::download::privateDirectory(directory))){
        if(directory>=0)close(directory);
        return false;
    }
    const int file=openat(directory,"catalog",O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    struct stat identity{};
    const bool saved=file>=0&&!fstat(file,&identity)&&S_ISREG(identity.st_mode)&&
        identity.st_nlink==1&&(!volume_.isEmpty() || (identity.st_uid==geteuid()&&!(identity.st_mode&0077)))&&
        !fsync(file)&&!fsync(directory);
    if(file>=0)close(file);
    close(directory);
    return saved;
}

QString OfflineVault::checkpointPath(const QByteArray& id)const
{
    if(!ready()||id.size()!=int(Id{}.size()))return {};
    return QDir(directory_).filePath(QStringLiteral("upload-")+QString::fromLatin1(id.toHex())+
                                     QStringLiteral(".checkpoint"));
}

bool OfflineVault::saveUploadCheckpoint(const QByteArray& id,const QByteArray& checkpoint)
{
    const auto path=checkpointPath(id);
    if(path.isEmpty()||checkpoint.size()<=6||std::size_t(checkpoint.size())>mf::uploadCheckpoint::limit||
       !checkpoint.startsWith(mf::uploadCheckpoint::magic))return false;
    FileSink sink(path);
    auto key=keyBytes(key_);
    mf::vault::Sealer seal(sink,key,objectBytes(id),mf::uploadCheckpoint::limit);
    sodium_memzero(key.data(),key.size());
    return seal.append(reinterpret_cast<const unsigned char*>(checkpoint.constData()),
                       std::size_t(checkpoint.size()))==Result::Complete&&seal.finish()==Result::Complete;
}

QByteArray OfflineVault::uploadCheckpoint(const QByteArray& id)const
{
    const auto path=checkpointPath(id);
    const QFileInfo info(path);
    if (path.isEmpty() || info.isSymLink() || !info.isFile()) return {};
    std::ifstream input(QFile::encodeName(path).constData(),std::ios::binary);
    CatalogSink sink;
    auto key=keyBytes(key_);
    const auto result=mf::vault::open(input,sink,key,objectBytes(id),mf::uploadCheckpoint::limit);
    sodium_memzero(key.data(),key.size());
    if(result!=Result::Complete)return {};
    QByteArray data;
    data.swap(sink.bytes);
    return data;
}

void OfflineVault::removeUploadCheckpoint(const QByteArray& id)
{
    const auto path=checkpointPath(id);
    if(!path.isEmpty())QFile::remove(path);
}

bool OfflineVault::setTransfers(const QString& account, const QJsonArray& jobs, const QJsonArray& history)
{
    return accepts(account) && save(account, copies_, syncRules_, uploadBatch_, jobs, history);
}
bool OfflineVault::setByteLimit(const QString& account,quint64 limit)
{
    if(!accepts(account)||limit<quota||limit>maximumOfflineBytes||
       byteLimit_-availableBytes(QString())>limit)return false;
    const auto previous=byteLimit_;
    byteLimit_=limit;
    if(save(account,copies_,syncRules_,uploadBatch_,transferQueue_,transferHistory_))return true;
    byteLimit_=previous;
    return false;
}

bool OfflineVault::save(const QString& account, const QList<Copy>& copies, const QJsonObject& rules,
                       const QJsonObject& uploadBatch, const QJsonArray& transferQueue, const QJsonArray& transferHistory)
{
    if (copies.size() > maxCopies || rules.size() > syncRuleLimit || transferQueue.size() > queueLimit ||
        transferHistory.size() > historyLimit) return false;
    QJsonArray encoded;
    QSet<QByteArray> objects;
    quint64 remaining = byteLimit_;
    for (const auto& copy : copies) {
        const auto item = encode(copy);
        Copy validated;
        if (!decode(item, validated, remaining, objects)) return false;
        encoded.append(item);
    }
    const auto document = QJsonDocument(QJsonObject{{"version", 1}, {"account", account}, {"copies", encoded},
        {"syncRules", rules}, {"uploadBatch", uploadBatch}, {"transferQueue", transferQueue},
        {"transferHistory", transferHistory}, {"transferReconnect",transferReconnect_&&!transferQueue.isEmpty()},
        {"deferredDownload",deferredDownload_},{"folderCopy",folderCopy_},
        {"fileRequests",fileRequests_},{"byteLimit",QString::number(byteLimit_)}});
    const auto data = document.toJson(QJsonDocument::Compact);
    if (quint64(data.size()) > catalogLimit) return false;
    std::istringstream input(data.toStdString());
    FileSink sink(QDir(directory_).filePath("catalog"));
    auto key = keyBytes(key_);
    const auto result = mf::vault::seal(input, sink, key, catalogId, catalogLimit);
    sodium_memzero(key.data(), key.size());
    if (result != Result::Complete) return false;
    account_ = account;
    copies_ = copies;
    syncRules_ = rules;
    uploadBatch_ = uploadBatch;
    transferQueue_ = transferQueue;
    if (transferQueue.isEmpty()) transferReconnect_=false;
    transferHistory_ = transferHistory;
    clearOrphans();
    return true;
}

bool OfflineVault::decrypt(const QString& copyId, const QString& objectId, const QString& destination,
                           QString& name, quint64& bytes) const
{
    if (!ready()) return false;
    for (const auto& file : copy(copyId).files) {
        if (file.object != objectId.toLatin1()) continue;
        const auto source = filePath(file.object);
        const QFileInfo info(source);
        if (info.isSymLink() || !info.isFile()) return false;
        std::ifstream input(QFile::encodeName(source).constData(), std::ios::binary);
        FileSink sink(destination);
        auto key = keyBytes(key_);
        const auto result = mf::vault::open(input, sink, key, objectBytes(QByteArray::fromHex(file.object)), file.bytes);
        sodium_memzero(key.data(), key.size());
        if (result != Result::Complete || quint64(QFileInfo(destination).size()) != file.bytes) return false;
        name = file.path.last();
        bytes = file.bytes;
        return true;
    }
    return false;
}

void OfflineVault::discard(const QList<File>& files)
{
    if (!ready()) return;
    for (const auto& file : files) if (validObject(file.object)) QFile::remove(filePath(file.object));
}

void OfflineVault::clearOrphans()
{
    QSet<QString> keep;
    for (const auto& copy : copies_) {
        for (const auto& file : copy.files) keep.insert(QString::fromLatin1(file.object) + ".mfv");
    }
    const QDir dir(directory_);
    for (const auto& name : dir.entryList(QStringList() << "*.mfv", QDir::Files | QDir::NoSymLinks)) {
        if (validObject(QFile::encodeName(name.left(name.size() - 4))) && !keep.contains(name))
            QFile::remove(dir.filePath(name));
    }
}

