#include "../src/offlinevault.h"
#include "../src/ramworkspace.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <cassert>
#include <sqlite3.h>
#include <chrono>
#include <thread>
#include <sys/stat.h>

namespace {
void write(const QString& path,const QByteArray& data){
    QFile file(path);
    assert(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    assert(file.write(data)==data.size());
}

QByteArray read(const QString& path){
    QFile file(path);
    assert(file.open(QIODevice::ReadOnly));
    return file.readAll();
}
}

int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    QCoreApplication::setApplicationName(QStringLiteral("DriveFishOfflineTest"));
    QTemporaryDir tmp;
    assert(tmp.isValid());
    qputenv("XDG_DATA_HOME",QFile::encodeName(tmp.path()));
    const auto key=OfflineVault::newKey();
    assert(key.size()==32);
    const QString slot=QStringLiteral("00000000-0000-4000-8000-000000000123");
    const QString source=QDir(tmp.path()).filePath(QStringLiteral("source"));
    const QString exportPath=QDir(tmp.path()).filePath(QStringLiteral("export"));
    const auto marker=QByteArray("private-payload",15) + QByteArray(130000,'q');
    write(source,marker);

    OfflineVault vault;
    assert(vault.unlock(slot,key));
    OfflineVault::Copy copy;
    copy.folder=true;
    copy.id=QStringLiteral("0000000000000001");
    copy.name=QStringLiteral("Private folder");
    copy.updated=QDateTime::currentMSecsSinceEpoch();
    OfflineVault::File file;
    file.id=QStringLiteral("0000000000000002");
    file.path=QStringList()<<QStringLiteral("Documents")<<QStringLiteral("Private payload.pdf");
    file.bytes=quint64(marker.size());
    assert(vault.store(file,source));
    copy.files.append(file);
    assert(vault.commit(QStringLiteral("account-1"),copy));
    assert(!vault.accepts(QStringLiteral("account-2")));
    const auto rules=QJsonObject{{"rule",QJsonObject{{"name","private-sync-checkpoint"}}}};
    assert(!vault.setSyncRules(QStringLiteral("account-2"),rules));
    assert(vault.setSyncRules(QStringLiteral("account-1"),rules));
    QJsonArray uploadPaths;
    for (int i = 0; i < 20; ++i)
        uploadPaths.append(QStringLiteral("/home/defaultuser/Documents/private-upload-%1.txt").arg(i));
    const auto batch=QJsonObject{{"folder","0000000000000001"},{"label","private-upload-destination"},
                                 {"paths",uploadPaths}};
    assert(vault.setUploadBatch(QStringLiteral("account-1"),batch));
    const QJsonArray queue{QJsonObject{{"name","private-queued-file"},{"kind","download"}}};
    assert(!vault.setTransferQueue(QStringLiteral("account-2"),queue));
    assert(vault.setTransferQueue(QStringLiteral("account-1"),queue));
    assert(!vault.setTransferReconnect(QStringLiteral("account-2"),true));
    assert(vault.setTransferReconnect(QStringLiteral("account-1"),true));
    const QJsonObject deferred{{"account","account-1"},{"name","private-interrupted-download"}};
    assert(!vault.setDeferredDownload(QStringLiteral("account-2"),deferred));
    assert(vault.setDeferredDownload(QStringLiteral("account-1"),deferred));
    const QJsonObject folderCopy{{"local","/tmp/private-folder-copy"},{"upload",true},
        {"baseline",QJsonObject{{"private-finished-file",QJsonObject{{"cloud","0000000000000002"}}}}},
        {"pending",QJsonObject{{"private-unconfirmed-file",true}}}};
    assert(!vault.setFolderCopy(QStringLiteral("account-2"),folderCopy));
    assert(vault.setFolderCopy(QStringLiteral("account-1"),folderCopy));
    assert(vault.syncCatalog());
    const QJsonArray history{QJsonObject{{"id","1"},{"name","private-completed-file"},{"kind","download"}}};
    assert(!vault.setTransfers(QStringLiteral("account-2"),queue,history));
    assert(vault.setTransfers(QStringLiteral("account-1"),queue,history));
    const QJsonObject requests{{copy.id,QJsonObject{{"page","abcdefghijk"},{"upload","zyxwvutsrqp"}}}};
    assert(!vault.setFileRequests(QStringLiteral("account-2"),requests));
    assert(vault.setFileRequests(QStringLiteral("account-1"),requests));
    const QByteArray resumeId(32,'u'),checkpoint("MFUL1:private-sdk-upload-state");
    assert(vault.saveUploadCheckpoint(resumeId,checkpoint)&&vault.uploadCheckpoint(resumeId)==checkpoint);
    assert(!vault.setByteLimit(QStringLiteral("account-1"),OfflineVault::quota-1));
    const quint64 expandedLimit = 96ULL*1024*1024*1024;
    assert(vault.setByteLimit(QStringLiteral("account-1"),expandedLimit));
    OfflineVault::Copy edit;
    edit.id = QStringLiteral("ed17000000000001");
    edit.name = QStringLiteral("Editable draft.pdf");
    edit.localEdit = true;
    edit.updated = copy.updated;
    OfflineVault::File edited = file;
    edited.id = edit.id;
    edited.path = QStringList() << edit.name;
    assert(vault.store(edited,source));
    edit.files.append(edited);
    assert(vault.commit(QStringLiteral("account-1"),edit));
    auto rejected=copy;
    rejected.name=QStringLiteral("../invalid");
    assert(!vault.commit(QStringLiteral("account-1"),rejected));

    const QDir stored(QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("offline-"+slot));
    const auto catalog=stored.filePath("catalog");
    const auto blob=stored.filePath(QString::fromLatin1(file.object)+".mfv");
    assert(!read(catalog).contains("Private")&&!read(catalog).contains("account-1"));
    assert(!read(blob).contains("private-payload"));
    assert(!read(catalog).contains("private-queued-file")&&!read(catalog).contains("Editable draft"));
    assert(!read(catalog).contains("private-interrupted-download"));
    assert(!read(catalog).contains("private-folder-copy")&&!read(catalog).contains("private-unconfirmed-file"));
    assert(!read(catalog).contains("private-sync-checkpoint")&&!read(catalog).contains("private-upload-destination"));
    assert(!read(catalog).contains("private-completed-file")&&!read(catalog).contains("abcdefghijk"));
    const auto protectedUpload=stored.filePath("upload-"+QString::fromLatin1(resumeId.toHex())+".checkpoint");
    assert(!read(protectedUpload).contains("private-sdk-upload-state"));

    // The first snapshot must capture rows still in the source WAL. Only the
    // authenticated envelope may leave the temporary RAM directory.
    const auto nodeContext=QByteArray(32,'n');
    const auto nodeFile=QStringLiteral("megaclient_statecache17_test-session.db");
    QTemporaryDir nodeRam(QStringLiteral("/dev/shm/storagem-cache-test-XXXXXX"));
    assert(nodeRam.isValid());
    const auto sdk=QDir(nodeRam.path()).filePath("sdk-1");
    assert(mkdir(QFile::encodeName(sdk).constData(),0700)==0);
    const auto awaitCache = [&vault](OfflineVault::NodeCacheReport& report) {
        for (int attempt=0; attempt<1000; ++attempt) {
            const auto result=vault.finishNodeCache(report);
            if (result!=OfflineVault::NodeCacheResult::Pending) return result;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        assert(false && "Cache task timed out");
        return OfflineVault::NodeCacheResult::Failed;
    };
    const auto statusFile=QStringLiteral("megaclient_statecache17_status_test-session.db");
    sqlite3* statusDatabase=nullptr;
    assert(sqlite3_open(QFile::encodeName(QDir(sdk).filePath(statusFile)).constData(),&statusDatabase)==SQLITE_OK);
    assert(sqlite3_exec(statusDatabase,"CREATE TABLE statecache(id INTEGER PRIMARY KEY, content BLOB);",
                        nullptr,nullptr,nullptr)==SQLITE_OK);
    assert(sqlite3_close(statusDatabase)==SQLITE_OK);
    OfflineVault::NodeCacheReport nodeReport;
    assert(vault.startNodeCache(OfflineVault::NodeCacheTask::Save,nodeRam.path(),nodeContext));
    assert(awaitCache(nodeReport)==OfflineVault::NodeCacheResult::Failed);
    assert(nodeReport.reason && QByteArray(nodeReport.reason)=="TREE_DATABASE_MISSING");
    sqlite3* liveDatabase=nullptr;
    assert(sqlite3_open(QFile::encodeName(QDir(sdk).filePath(nodeFile)).constData(),&liveDatabase)==SQLITE_OK);
    assert(sqlite3_exec(liveDatabase,"PRAGMA journal_mode=WAL; PRAGMA wal_autocheckpoint=0;"
                      "CREATE TABLE nodes(name TEXT); INSERT INTO nodes VALUES('private-node-fixture');",
                      nullptr,nullptr,nullptr)==SQLITE_OK);
    assert(vault.startNodeCache(OfflineVault::NodeCacheTask::Save,nodeRam.path(),nodeContext));
    assert(awaitCache(nodeReport)==OfflineVault::NodeCacheResult::Complete);
    assert(!nodeReport.reason && nodeReport.bytes > 0 && nodeReport.sqliteCode == SQLITE_OK);
    assert(sqlite3_close(liveDatabase)==SQLITE_OK);
    const auto nodePath=QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("node-cache-v1/")+slot+QStringLiteral(".mfv"));
    const auto ciphertext=read(nodePath);
    assert(!ciphertext.contains("private-node-fixture")&&!ciphertext.contains(nodeFile.toUtf8()));
    QTemporaryDir warmRam(QStringLiteral("/dev/shm/storagem-cache-warm-XXXXXX"));
    assert(warmRam.isValid() && vault.nodeCacheRestoreSpace()>0);
    assert(vault.startNodeCache(OfflineVault::NodeCacheTask::Restore,warmRam.path(),nodeContext));
    assert(awaitCache(nodeReport)==OfflineVault::NodeCacheResult::Complete);
    assert(!QFile::exists(QDir(warmRam.path()).filePath("resume-node-cache/"+statusFile)));
    sqlite3* restoredDatabase=nullptr;
    const auto restoredFile=QDir(warmRam.path()).filePath("resume-node-cache/"+nodeFile);
    assert(sqlite3_open_v2(QFile::encodeName(restoredFile).constData(),&restoredDatabase,
                           SQLITE_OPEN_READONLY,nullptr)==SQLITE_OK);
    sqlite3_stmt* row=nullptr;
    assert(sqlite3_prepare_v2(restoredDatabase,"SELECT name FROM nodes",-1,&row,nullptr)==SQLITE_OK);
    assert(sqlite3_step(row)==SQLITE_ROW);
    assert(QByteArray(reinterpret_cast<const char*>(sqlite3_column_text(row,0)))=="private-node-fixture");
    assert(sqlite3_finalize(row)==SQLITE_OK && sqlite3_close(restoredDatabase)==SQLITE_OK);
    QTemporaryDir differentSession(QStringLiteral("/dev/shm/storagem-cache-wrong-XXXXXX"));
    assert(differentSession.isValid());
    assert(vault.startNodeCache(OfflineVault::NodeCacheTask::Restore,differentSession.path(),QByteArray(32,'x')));
    assert(awaitCache(nodeReport)==OfflineVault::NodeCacheResult::Failed);
    assert(nodeReport.reason && QByteArray(nodeReport.reason)=="INVALID_SNAPSHOT_CONTENT");
    assert(!QDir(differentSession.path()).exists("resume-node-cache")&&!QFile::exists(nodePath));
    write(nodePath,ciphertext);
    OfflineVault::discardNodeCache(slot);
    assert(!QFile::exists(nodePath) && QFile::exists(catalog));

    // The in-process handoff moves only the closed SDK directory and keeps
    // the same database inode, even for a tree too large to duplicate in RAM.
    const auto previousTree = QDir(sdk).filePath(nodeFile);
    const auto transfer = QDir(nodeRam.path()).filePath("transfer");
    write(transfer, "previous worker only");
    struct stat before{}, after{};
    assert(stat(QFile::encodeName(previousTree).constData(), &before) == 0);
    auto handoff = mf::ram::stageNodeCache(nodeRam.path());
    assert(handoff && mf::ram::isPrivate(handoff->path()));
    const auto movedTree = QDir(handoff->path()).filePath("resume-node-cache/" + nodeFile);
    assert(stat(QFile::encodeName(movedTree).constData(), &after) == 0);
    assert(before.st_dev == after.st_dev && before.st_ino == after.st_ino);
    assert(!QFile::exists(previousTree) && QFile::exists(transfer));
    assert(!mf::ram::stageNodeCache(nodeRam.path()));
    handoff.reset();
    assert(!QFile::exists(movedTree));

    vault.lock();
    assert(!vault.transferReconnect()&&vault.copies().isEmpty()&&vault.syncRules().isEmpty()&&vault.transferQueue().isEmpty()&&
           vault.transferHistory().isEmpty()&&vault.fileRequests().isEmpty());
    const QString secondSlot=QStringLiteral("00000000-0000-4000-8000-000000000124");
    const auto secondKey=OfflineVault::newKey();
    assert(vault.unlock(secondSlot,secondKey)&&vault.bind(QStringLiteral("account-2")));
    assert(vault.account()==QStringLiteral("account-2")&&!vault.bind(QStringLiteral("account-1")));
    assert(vault.folderCopy().isEmpty());
    assert(vault.uploadCheckpoint(resumeId).isEmpty());
    assert(vault.copies().isEmpty()&&vault.syncRules().isEmpty()&&vault.transferQueue().isEmpty()&&
           vault.transferHistory().isEmpty()&&vault.fileRequests().isEmpty());
    vault.lock();
    assert(!vault.unlock(slot,secondKey));
    assert(vault.unlock(slot,key));
    assert(vault.transferReconnect());
    assert(vault.deferredDownload()==deferred);
    assert(vault.folderCopy()==folderCopy);
    assert(vault.setFolderCopy(QStringLiteral("account-1"),QJsonObject())&&vault.folderCopy().isEmpty());
    assert(vault.setDeferredDownload(QStringLiteral("account-1"),QJsonObject())&&vault.deferredDownload().isEmpty());
    assert(vault.setTransferReconnect(QStringLiteral("account-1"),false)&&!vault.transferReconnect());
    assert(vault.uploadCheckpoint(resumeId)==checkpoint);
    vault.removeUploadCheckpoint(resumeId);
    assert(!QFile::exists(protectedUpload));
    assert(vault.byteLimit()==expandedLimit);
    {
        OfflineVault reserved(1ULL<<60);
        assert(reserved.unlock(slot,key));
        assert(reserved.writableBytes()==0);
        assert(!reserved.beginStore(1));
    }
    assert(vault.copies().size()==2&&vault.files(copy.id).size()==1&&vault.syncRules()==rules&&
           vault.uploadBatch()==batch&&vault.transferQueue()==queue&&vault.transferHistory()==history&&
           vault.fileRequests()==requests);
    QString name;
    quint64 bytes=0;
    assert(vault.decrypt(copy.id,QString::fromLatin1(file.object),exportPath,name,bytes));
    assert(name==file.path.last()&&bytes==file.bytes&&read(exportPath)==marker);
    assert(QFile::remove(exportPath));

    assert(vault.copy(edit.id).localEdit);
    assert(vault.decrypt(edit.id,QString::fromLatin1(edited.object),exportPath,name,bytes));
    assert(name == edit.name && read(exportPath) == marker);
    assert(QFile::remove(exportPath));
    assert(vault.remove(edit.id));
    assert(vault.transferQueue()==queue&&vault.transferHistory()==history);

    auto tampered=read(blob);
    tampered[tampered.size()-1]=char(tampered.at(tampered.size()-1)^1);
    write(blob,tampered);
    assert(!vault.decrypt(copy.id,QString::fromLatin1(file.object),exportPath,name,bytes));
    assert(!QFile::exists(exportPath));
    assert(vault.remove(copy.id));
    assert(!QFile::exists(blob));
    vault.lock();
    assert(vault.unlock(slot,key)&&vault.copies().isEmpty()&&vault.syncRules()==rules);
}
