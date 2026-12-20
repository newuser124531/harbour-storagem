#include "accountpreview.h"
#include "workerreply.h"
#include <QVariant>
#include <Secrets/plugininforequest.h>
#include <Secrets/plugininfo.h>
#include <Secrets/createcollectionrequest.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletecollectionrequest.h>
#include <Secrets/secret.h>
#include <Secrets/result.h>
#include <QGuiApplication>
#include <QCoreApplication>
#include <utility>
#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QUuid>
#include <QCryptographicHash>
#include <QProcessEnvironment>
#include <QPointer>
#include <unistd.h>
using namespace Sailfish::Secrets;
namespace {
const QString pluginName=QStringLiteral("org.sailfishos.secrets.plugin.encryptedstorage.sqlcipher");
const QByteArray publicToken("MGF-DEMO-SESSION-V003");
bool validId(const QString& id) { return QRegularExpression(QStringLiteral("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$")).match(id).hasMatch() && id.size()==36; }
}
AccountPreview::AccountPreview(QObject *parent): QObject(parent), journal_(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)+QStringLiteral("/account-demo-v003.ini"),QSettings::IniFormat),manager_(this) {
    workerTimer_.setSingleShot(true); storageTimer_.setSingleShot(true);
    connect(&workerTimer_,&QTimer::timeout,this,[this]{ failWorker(workerStarted_?tr("reply deadline"):tr("startup deadline")); });
    deferredTimer_.setSingleShot(true); foregroundTimer_.setSingleShot(true);
    connect(&deferredTimer_,&QTimer::timeout,this,&AccountPreview::expireDeferred);
    connect(&foregroundTimer_,&QTimer::timeout,this,&AccountPreview::advanceDeferred);
    connect(&storageTimer_,&QTimer::timeout,this,[this]{ timedOut_=true; phase_=Recovery; stopWorker(); append(tr("Storage request deadline: outcome uncertain. Do not retry; reboot if still pending.")); });
    connect(static_cast<QGuiApplication*>(QCoreApplication::instance()),&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState state){
        if(state!=Qt::ApplicationActive) { foregroundTimer_.stop(); backgrounded(); }
        else scheduleDeferred();
        emit changed();
    });
    initialiseJournal();
}
AccountPreview::~AccountPreview() {
    stopWorker();
    storageTimer_.stop(); deferredTimer_.stop(); foregroundTimer_.stop();
    if(request_) { request_->disconnect(this); delete request_; request_=nullptr; }
}
bool AccountPreview::foreground() const { return getuid()!=0 && geteuid()!=0 && QGuiApplication::applicationState()==Qt::ApplicationActive; }
void AccountPreview::append(const QString &s) { log_.append(QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm:ss'Z' "))+s); while(log_.size()>80) log_.removeFirst(); emit changed(); }
QString AccountPreview::state() const {
    switch(phase_) {
    case Empty:return tr("Signed out"); case Mfa:return tr("Demo MFA required"); case Token:return tr("Ready to save demo session");
    case Created:return deferred_==StoreAfterCreate?tr("Waiting for the system dialogue to close"):tr("Collection created · save demo session"); case Saved:return tr("Session saved · locked"); case ResumeReady:return tr("Waiting for the system dialogue to close"); case Active:return tr("Demo account active"); case Recovery:return tr("Recovery / cleanup required"); case Blocked:return tr("Storage unavailable or recovery blocked");
    } return tr("Unavailable");
}
void AccountPreview::initialiseJournal() {
    journal_.setFallbacksEnabled(false);
    const auto dir=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (getuid()==0 || geteuid()==0 || dir.isEmpty() || !QDir().mkpath(dir)) { append(tr("Demo journal unavailable.")); return; }
    lock_.reset(new QLockFile(dir+QStringLiteral("/account-demo-v003.lock"))); lock_->setStaleLockTime(0);
    if(!lock_->tryLock(0)) { append(tr("Another account preview is running.")); return; }
    QFile boot(QStringLiteral("/proc/sys/kernel/random/boot_id")); if(boot.open(QIODevice::ReadOnly)) bootId_=QString::fromLatin1(boot.readAll()).trimmed();
    journal_.sync(); id_=journal_.value(QStringLiteral("id")).toString();
    const auto savedPhase=journal_.value(QStringLiteral("phase")).toString(), pending=journal_.value(QStringLiteral("in-flight-boot")).toString();
    if (!validId(bootId_) || journal_.status()!=QSettings::NoError || (!id_.isEmpty()&&!validId(id_)) || (!pending.isEmpty()&&(!validId(pending)||id_.isEmpty())) || (id_.isEmpty()&&(!savedPhase.isEmpty()||!pending.isEmpty())) || (!id_.isEmpty()&&savedPhase!=QStringLiteral("creating")&&savedPhase!=QStringLiteral("saved")&&savedPhase!=QStringLiteral("removing"))) { append(tr("Invalid public recovery metadata. No storage operation made.")); return; }
    if(pending==bootId_) { append(tr("Earlier request uncertain on this boot. Restart phone before exact demo cleanup.")); return; }
    available_=true;
    phase_=id_.isEmpty()?Empty:((pending.isEmpty()&&savedPhase==QStringLiteral("saved"))?Saved:Recovery);
    append(tr("Demo preview ready. No MEGA credentials accepted."));
}
bool AccountPreview::persist(const QString &phase,bool pending) {
    if(id_.isEmpty()) { journal_.remove(QStringLiteral("id")); journal_.remove(QStringLiteral("phase")); journal_.remove(QStringLiteral("in-flight-boot")); }
    else { journal_.setValue(QStringLiteral("id"),id_); journal_.setValue(QStringLiteral("phase"),phase); if(pending) journal_.setValue(QStringLiteral("in-flight-boot"),bootId_); else journal_.remove(QStringLiteral("in-flight-boot")); }
    journal_.sync();
    if(journal_.status()!=QSettings::NoError) { available_=false; phase_=Blocked; stopWorker(); append(tr("Cannot commit recovery metadata. Stopped.")); return false; }
    return true;
}
QString AccountPreview::collection() const { return QStringLiteral("MGA")+QString::fromLatin1(QCryptographicHash::hash(id_.toUtf8(),QCryptographicHash::Sha256).toHex().left(28)); }
void AccountPreview::run(Request *r,const QString &label,bool mutating,Done done,bool deleting) {
    if(request_||!available_||!foreground()) { r->deleteLater(); append(tr("Storage request refused outside active foreground.")); return; }
    // Reads also get a marker because uncertain daemon operations must not overlap.
    if(mutating && (!validId(id_) || !persist(journal_.value(QStringLiteral("phase")).toString(),true))) { r->deleteLater(); return; }
    request_=r; timedOut_=false; r->setManager(&manager_); QPointer<Request> guard(r);
    auto finish=[this,r,guard,label,mutating,done,deleting] {
        if(!guard||request_!=r||r->status()!=Request::Finished) return;
        storageTimer_.stop(); const auto result=r->result(); const bool ok=result.code()==Result::Succeeded;
        const bool absent=deleting && !ok && result.errorCode()==Result::InvalidCollectionError;
        request_=nullptr;
        if(mutating && !ok && !absent) { available_=false; phase_=Blocked; stopWorker(); append(label+tr(": failed; reboot before recovery (service code %1).").arg(int(result.errorCode()))); }
        else if(timedOut_) { // Keep marker on ambiguous outcome. No automatic continuation.
            available_=false; phase_=Blocked; stopWorker(); append(label+tr(": late result. Reboot before recovery."));
        } else {
            append(label+(ok?tr(": PASS"):absent?tr(": collection absent"):tr(": failed (service code %1)").arg(int(result.errorCode()))));
            done(ok||absent);
        }
        r->deleteLater(); emit changed();
    };
    connect(r,&Request::statusChanged,this,finish,Qt::QueuedConnection); storageTimer_.start(60000); r->startRequest(); QTimer::singleShot(0,r,finish); emit changed();
}
void AccountPreview::discover(Done done) {
    if(plugin_) { done(true); return; }
    auto *r=new PluginInfoRequest(this);
    run(r,tr("Discover encrypted storage"),false,[this,r,done](bool ok){
        plugin_=false; if(ok) for(const auto& info:r->encryptedStoragePlugins()) if(info.name()==pluginName) plugin_=true;
        if(!plugin_) append(tr("SQLCipher backend unavailable. No fallback."));
        done(plugin_);
    });
}
void AccountPreview::clearDrive() {
    driveEntries_.clear(); driveId_.clear(); driveParent_.clear(); driveTitle_.clear();
    driveOffset_=driveTotal_=requestedOffset_=0; requestedFolder_.clear();
}
void AccountPreview::stopWorker() {
    workerTimer_.stop(); expected_.clear(); output_.clear(); workerDone_=Done(); workerStarted_=false; clearDrive();
    if(worker_) { auto *p=worker_; worker_=nullptr; p->disconnect(this); if(p->state()!=QProcess::NotRunning) p->kill(); p->deleteLater(); }
}
void AccountPreview::failWorker(const QString& reason) {
    stopWorker();
    if(phase_!=Blocked) phase_=id_.isEmpty()?Empty:(journal_.value(QStringLiteral("phase")).toString()==QStringLiteral("saved") && !request_ ? Saved : Recovery);
    append(tr("Demo worker stopped (%1); no active session retained.").arg(reason));
}
void AccountPreview::backgrounded() {
    if(!worker_) return;
    stopWorker();
    if(phase_==Active||phase_==Saved) { phase_=Saved; append(tr("Demo session suspended on application inactivity.")); }
    else if(phase_==Mfa||phase_==Token) { phase_=id_.isEmpty()?Empty:Recovery; append(tr("Demo sign-in cancelled on application inactivity.")); }
    else { emit changed(); }
}
void AccountPreview::receiveWorker(QProcess* p,bool exited) {
    if(worker_!=p)return;
    // Bound the retained response. No raw worker output is logged.
    const auto chunk=p->readAllStandardOutput();
    const int limit=expected_=="DRIVE-PAGE"?int(mf::drive::maxFrame):96;
    if(chunk.size()>limit-output_.size()) {failWorker(tr("oversized reply"));return;}
    output_+=chunk;
    const auto status=mf::inspectReply(expected_.toStdString(),output_.toStdString(),workerStarted_&&p->state()==QProcess::Running,exited);
    if(status==mf::Reply::Invalid) {failWorker(tr("unexpected reply or premature exit"));return;}
    if(status!=mf::Reply::Complete) {if(exited)failWorker(tr("missing terminal acknowledgement"));return;}
    if(!foreground()) {backgrounded();return;}
    const bool drive=expected_=="DRIVE-PAGE";
    bool success=true;
    if(drive) {
        if(output_=="DRIVE-ERROR\n")success=false;
        else if(!acceptDriveReply(output_)) {failWorker(tr("invalid directory page"));return;}
    }
    workerTimer_.stop(); expected_.clear(); output_.clear(); auto done=std::move(workerDone_); workerDone_=Done();
    if(done)done(success);
    emit changed();
}
void AccountPreview::startWorker(const QByteArray &command,const QByteArray &expected) {
    if(!foreground()||worker_||!available_||request_||deferred_!=NoAction) return;
    auto *p=new QProcess(this); worker_=p; workerStarted_=false; QProcessEnvironment env; env.insert(QStringLiteral("PATH"),QStringLiteral("/usr/bin:/bin")); env.insert(QStringLiteral("LC_ALL"),QStringLiteral("C"));
    p->setProcessEnvironment(env); p->setWorkingDirectory(QStringLiteral("/")); p->setStandardErrorFile(QStringLiteral("/dev/null"));
    expected_=QByteArray("READY\n"); output_.clear(); workerDone_=[this,command,expected](bool ok){if(ok) send(command,expected,[this,expected](bool success){if(!success)return; if(expected=="MFA\n") {phase_=Mfa; append(tr("Synthetic MFA challenge ready."));} else if(expected=="ACTIVE\n"){phase_=Active; append(tr("Demo session restored from encrypted storage."));}});};
    connect(p,&QProcess::started,this,[this,p]{if(worker_!=p)return; workerStarted_=true; receiveWorker(p);});
    connect(p,&QProcess::readyReadStandardOutput,this,[this,p]{receiveWorker(p);});
    connect(p,static_cast<void(QProcess::*)(QProcess::ProcessError)>(&QProcess::error),this,[this,p](QProcess::ProcessError e){if(worker_==p)failWorker(tr("process error %1").arg(int(e)));});
    connect(p,static_cast<void(QProcess::*)(int,QProcess::ExitStatus)>(&QProcess::finished),this,[this,p](int code,QProcess::ExitStatus status){
        if(worker_!=p)return;
        if(status==QProcess::NormalExit&&code==0&&expected_=="REVOKED\n") receiveWorker(p,true);
        else failWorker(tr("process exit %1, status %2").arg(code).arg(int(status)));
    });
    workerTimer_.start(10000);p->start(QStringLiteral("/usr/libexec/harbour-megafish/megafish-demo-worker"),QStringList()<<QStringLiteral("--demo-session"),QIODevice::ReadWrite);emit changed();
}
void AccountPreview::send(const QByteArray &command,const QByteArray &expected,Done done) {
    if(!worker_||!foreground()||!workerStarted_||!expected_.isEmpty()||worker_->state()!=QProcess::Running) {failWorker(tr("command outside ready foreground worker"));return;}
    expected_=expected; output_.clear(); workerDone_=std::move(done);workerTimer_.start(10000);
    if(worker_->write(command)!=command.size()) { failWorker(tr("pipe write failed")); return; }
    emit changed();
}
// Only the synthetic public fixture can be deferred across system dialogues.
// There is no live worker while the device authentication prompt is displayed.
void AccountPreview::defer(Deferred action) {
    deferred_=action; deferredAge_.start(); deferredTimer_.start(10000);
    if(action==RestoreAfterStorage)phase_=ResumeReady;
    scheduleDeferred(); emit changed();
}
void AccountPreview::scheduleDeferred() {
    if(deferred_!=NoAction&&foreground()&&!request_&&!worker_&&available_) foregroundTimer_.start(200);
}
void AccountPreview::expireDeferred() {
    if(deferred_==NoAction)return;
    const auto action=deferred_; deferred_=NoAction; foregroundTimer_.stop(); deferredTimer_.stop();
    if(available_)phase_=action==StoreAfterCreate?Created:Saved;
    append(tr("System dialogue continuation expired; use the available action."));
}
void AccountPreview::advanceDeferred() {
    if(deferred_==NoAction)return;
    if(deferredAge_.elapsed()>=10000) {expireDeferred();return;}
    if(!foreground()||request_||worker_||!available_)return;
    const auto action=deferred_; deferred_=NoAction; deferredTimer_.stop();
    if(action==StoreAfterCreate&&phase_==Created)store();
    else if(action==RestoreAfterStorage&&phase_==ResumeReady) {phase_=Saved;startWorker("RESTORE MGF-DEMO-SESSION-V003\n","ACTIVE\n");}
    emit changed();
}
bool AccountPreview::prepareLiveTrial() {
    if (!foreground() || busy()) return false;
    // Suspend the synthetic worker, retaining any saved demo fixture and
    // recovery markers exactly as they are. Do not perform Secrets calls.
    if (worker_) failWorker(tr("switching to MEGA account trial"));
    return !worker_;
}
void AccountPreview::begin() { if(canBegin()&&foreground()) startWorker("BEGIN\n","MFA\n"); }
void AccountPreview::mfa() { if(canMfa()&&foreground()) send("MFA\n","TOKEN MGF-DEMO-SESSION-V003\n",[this](bool ok){if(ok){phase_=Token;append(tr("Demo MFA accepted; synthetic token returned through pipe."));}}); }
void AccountPreview::save() { if(!canSave()||!foreground())return; if(phase_==Created){store();return;} discover([this](bool ok){if(ok&&foreground()&&phase_==Token&&worker_) { stopWorker(); append(tr("Public demo worker stopped before system authentication.")); createAndStore(); }}); }
void AccountPreview::createAndStore() {
    id_=QUuid::createUuid().toString().mid(1,36).toLower();
    if(!validId(id_)||!persist(QStringLiteral("creating"),false))return;
    auto *r=new CreateCollectionRequest(this);r->setCollectionName(collection());r->setAccessControlMode(SecretManager::OwnerOnlyMode);r->setCollectionLockType(CreateCollectionRequest::DeviceLock);r->setDeviceLockUnlockSemantic(SecretManager::DeviceLockRelock);r->setStoragePluginName(pluginName);r->setEncryptionPluginName(pluginName);r->setUserInteractionMode(SecretManager::SystemInteraction);
    run(r,tr("Create demo collection"),true,[this](bool ok){if(!ok)return; if(!persist(QStringLiteral("creating"),false))return; phase_=Created;defer(StoreAfterCreate);});
}
void AccountPreview::store() {
    Secret secret{Secret::Identifier(id_,collection(),pluginName)}; secret.setData(publicToken);secret.setType(Secret::TypeBlob);
    auto *r=new StoreSecretRequest(this);r->setSecretStorageType(StoreSecretRequest::CollectionSecret);r->setEncryptionPluginName(SecretManager::DefaultEncryptionPluginName);r->setUserInteractionMode(SecretManager::SystemInteraction);r->setSecret(secret);
    run(r,tr("Persist public demo session"),true,[this](bool ok){if(!ok||!persist(QStringLiteral("saved"),false))return; phase_=Saved;append(tr("DEMO SAVE PASS: public session persisted."));defer(RestoreAfterStorage);});
}
void AccountPreview::resume() { if(canResume()&&foreground())discover([this](bool ok){if(ok&&foreground()&&phase_==Saved)readSaved();}); }
void AccountPreview::readSaved() {
    auto *r=new StoredSecretRequest(this);r->setIdentifier(Secret::Identifier(id_,collection(),pluginName));r->setUserInteractionMode(SecretManager::SystemInteraction);
    run(r,tr("Retrieve public demo session"),true,[this,r](bool ok){if(!ok)return; const bool match=r->secret().data()==publicToken;if(!persist(QStringLiteral("saved"),false))return;if(!match){phase_=Recovery;append(tr("Demo token comparison failed; cleanup only."));return;}phase_=Saved;append(tr("Public demo read verified."));defer(RestoreAfterStorage);});
}
void AccountPreview::logoutDemo() { if(canLogout()&&foreground())send("REVOKE\n","REVOKED\n",[this](bool ok){if(ok){stopWorker();phase_=Recovery;append(tr("Synthetic revocation acknowledged (no remote MEGA account)."));if(foreground())removeSaved();}}); }
void AccountPreview::cleanup() { if(canCleanup()&&foreground())discover([this](bool ok){if(ok&&foreground()&&canCleanup())removeSaved();}); }
void AccountPreview::removeSaved() {
    if(!validId(id_)||!persist(QStringLiteral("removing"),false))return;
    auto *r=new DeleteCollectionRequest(this);r->setStoragePluginName(pluginName);r->setCollectionName(collection());r->setUserInteractionMode(SecretManager::SystemInteraction);
    run(r,tr("Remove exact demo session collection"),true,[this](bool ok){if(!ok)return;id_.clear();if(persist(QString(),false)){phase_=Empty;append(tr("DEMO SIGN-OUT PASS: local demo collection absent."));}} ,true);
}
void AccountPreview::copyReport(){if(auto *c=QGuiApplication::clipboard())c->setText(report());}

QString AccountPreview::driveRange() const {
    if(driveId_.isEmpty())return QString();
    if(!driveTotal_)return tr("Empty folder");
    return tr("%1–%2 of %3 items").arg(driveOffset_+1).arg(driveOffset_+driveEntries_.size()).arg(driveTotal_);
}
namespace {
QString displayName(const std::string& bytes) {
    QString value=QString::fromUtf8(bytes.data(),int(bytes.size()));
    // Preserve identity in the handle, not in the visible text. Prevent multiline
    // or control-character spoofing in names. The preview uses only public names.
    for(int i=0;i<value.size();++i)if(value.at(i).category()==QChar::Other_Control||value.at(i).category()==QChar::Other_Format||value.at(i).category()==QChar::Separator_Line||value.at(i).category()==QChar::Separator_Paragraph)value[i]=QChar(0xfffd);
    return value;
}
}
bool AccountPreview::acceptDriveReply(const QByteArray& reply) {
    mf::drive::Page page;
    if(phase_!=Active||!mf::drive::decode(reply.toStdString(),page)||page.offset!=std::size_t(requestedOffset_))return false;
    if(requestedFolder_==QStringLiteral("ROOT")) {if(page.parent!="-")return false;}
    else if(page.id!=requestedFolder_.toStdString())return false;
    QVariantList rows;
    for(const auto& e:page.entries) {
        QVariantMap row; row.insert(QStringLiteral("id"),QString::fromStdString(e.id)); row.insert(QStringLiteral("name"),displayName(e.name));
        row.insert(QStringLiteral("directory"),e.directory); row.insert(QStringLiteral("detail"),e.directory?tr("Folder"):tr("%1 bytes").arg(qulonglong(e.size))); rows.append(row);
    }
    driveEntries_=rows; driveId_=QString::fromStdString(page.id); driveParent_=QString::fromStdString(page.parent);driveTitle_=displayName(page.name);
    driveOffset_=int(page.offset); driveTotal_=int(page.total);return true;
}
void AccountPreview::listDrive(const QString& folder,int offset) {
    if(!canBrowse()||offset<0)return;
    const QByteArray command="LIST "+folder.toLatin1()+" "+QByteArray::number(offset)+"\n";
    std::string id; std::size_t parsedOffset=0;
    if(!mf::drive::request(command.left(command.size()-1).toStdString(),id,parsedOffset))return;
    requestedFolder_=folder;requestedOffset_=offset;
    send(command,"DRIVE-PAGE",[this](bool ok){append(ok?tr("Demo directory loaded."):tr("Demo directory unavailable; try another folder."));});
}
void AccountPreview::openDrive(){listDrive(QStringLiteral("ROOT"),0);}
void AccountPreview::openFolder(const QString& id){
    if(!canBrowse())return;
    for(const auto& row:driveEntries_){const auto item=row.toMap();if(item.value(QStringLiteral("id")).toString()==id&&item.value(QStringLiteral("directory")).toBool()){listDrive(id,0);return;}}
}
void AccountPreview::parentFolder(){if(driveHasParent())listDrive(driveParent_,0);}
void AccountPreview::previousPage(){if(driveHasPrevious())listDrive(driveId_,driveOffset_-int(mf::drive::pageSize));}
void AccountPreview::nextPage(){if(driveHasNext())listDrive(driveId_,driveOffset_+int(mf::drive::pageSize));}
