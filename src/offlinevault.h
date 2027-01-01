#pragma once

#include <QByteArray>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <memory>

class OfflineVault {
public:
    struct NodeCacheReport {
        const char* reason = nullptr;
        qint64 bytes = 0;
        int sqliteCode = 0;
    };

    struct File {
        QString id;
        QStringList path;
        QByteArray object;
        quint64 bytes = 0;
    };

    struct Copy {
        QString id;
        QString parent;
        QString name;
        bool folder = false;
        bool localEdit = false;
        QList<File> files;
        qint64 updated = 0;
    };

    class Writer {
    public:
        virtual ~Writer()=default;
        virtual bool append(const QByteArray& data)=0;
        virtual bool finish(File& file)=0;
    };

    explicit OfflineVault(quint64 freeSpaceReserve = 0);
    static QByteArray newKey();
    ~OfflineVault();
    bool unlock(const QString& slot, const QByteArray& key);
    void lock();
    bool ready() const;
    bool missingStorage() const { return missingStorage_ || (!storageFolder_.isEmpty() && !storagePresent()); }
    static QStringList removableVolumes();
    QString storageFolder() const { return storageFolder_; }
    static quint64 volumeFreeBytes(const QString& volume);
    quint64 moveCapacity(const QString& volume) const;
    bool startMove(const QString& volume);
    enum class MoveResult { Running, Moved, Failed };
    MoveResult finishMove();
    bool accepts(const QString& account) const;
    bool bind(const QString& account);
    QString account() const { return account_; }
    Copy copy(const QString& id) const;
    QVariantList copies() const;
    QVariantList files(const QString& id) const;
    quint64 availableBytes(const QString& replacing) const;
    bool store(File& file, const QString& source);
    std::unique_ptr<Writer> beginStore(quint64 bytes);
    bool commit(const QString& account, const Copy& copy);
    bool remove(const QString& id);
    static bool purgeProfileCopies(const QString& slot, bool checkOnly=false);
    enum class NodeCacheTask { Restore, Save };
    enum class NodeCacheResult { Pending, Complete, Failed };
    qint64 nodeCacheRestoreSpace() const;
    bool startNodeCache(NodeCacheTask task, const QString& ram, const QByteArray& context);
    NodeCacheResult finishNodeCache(NodeCacheReport& report);
    void cancelNodeCache();
    static void discardNodeCache(const QString& slot);
    bool decrypt(const QString& copyId, const QString& objectId, const QString& destination,
                 QString& name, quint64& bytes) const;
    QJsonObject fileRequests() const{return fileRequests_;}
    bool setFileRequests(const QString& account,const QJsonObject& requests);
    static constexpr int fileRequestLimit=64;
    QJsonObject syncRules() const { return syncRules_; }
    QJsonObject uploadBatch() const { return uploadBatch_; }
    bool setUploadBatch(const QString& account, const QJsonObject& batch);
    bool setSyncRules(const QString& account, const QJsonObject& rules);
    QJsonArray transferQueue() const { return transferQueue_; }
    QJsonArray transferHistory() const { return transferHistory_; }
    bool transferReconnect() const { return transferReconnect_; }
    bool setTransferReconnect(const QString& account, bool waiting);
    QJsonObject deferredDownload() const { return deferredDownload_; }
    QJsonObject folderCopy() const { return folderCopy_; }
    bool setFolderCopy(const QString& account,const QJsonObject& job);
    bool syncCatalog() const;
    bool setDeferredDownload(const QString& account, const QJsonObject& job);
    bool setTransferQueue(const QString& account, const QJsonArray& jobs);
    bool saveUploadCheckpoint(const QByteArray& id,const QByteArray& checkpoint);
    QByteArray uploadCheckpoint(const QByteArray& id)const;
    void removeUploadCheckpoint(const QByteArray& id);
    bool setTransfers(const QString& account, const QJsonArray& jobs, const QJsonArray& history);
    static constexpr int queueLimit = 256;
    static constexpr int historyLimit = 60;
    static constexpr int syncRuleLimit = 16;
    void discard(const QList<File>& files);

    static constexpr int maxCopies = 96;
    static constexpr int maxEntries = 512;
    static constexpr quint64 quota = 512ULL * 1024 * 1024;
    static constexpr quint64 maxFileBytes = 4ULL * 1024 * 1024 * 1024;
    static constexpr quint64 storageReserve = 20000000000ULL;
    quint64 byteLimit()const{return byteLimit_;}
    quint64 storageFreeBytes() const;
    quint64 writableBytes() const;
    bool setByteLimit(const QString& account,quint64 limit);

private:
    friend class LiveAccount;
    bool save(const QString& account, const QList<Copy>& copies, const QJsonObject& rules, const QJsonObject& uploadBatch,
              const QJsonArray& transferQueue, const QJsonArray& transferHistory);
    void clearOrphans();
    QString filePath(const QByteArray& object) const;
    QString checkpointPath(const QByteArray& id)const;
    struct Move;
    struct NodeCacheJob;
    bool storagePresent() const;
    void cancelMove();
    QString directory_, slot_, volume_, storageFolder_;
    quint64 device_ = 0, inode_ = 0;
    bool missingStorage_ = false;
    std::unique_ptr<Move> move_;
    std::unique_ptr<NodeCacheJob> nodeCacheJob_;
    QString account_;
    QByteArray key_;
    const quint64 freeSpaceReserve_;
    quint64 byteLimit_=quota;
    QList<Copy> copies_;
    QJsonObject syncRules_, uploadBatch_, fileRequests_;
    QJsonArray transferQueue_, transferHistory_;
    bool transferReconnect_=false;
    QJsonObject deferredDownload_, folderCopy_;
};
