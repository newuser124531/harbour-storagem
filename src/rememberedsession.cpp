#include "rememberedsession.h"
#include "offlinevault.h"
#include "../sdk/worker/account_wire.h"
#include <Secrets/createcollectionrequest.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletecollectionrequest.h>
#include <Secrets/secret.h>
#include <Secrets/result.h>
#include <QGuiApplication>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QDir>
#include <QFile>
#include <QPointer>
#include <QUuid>
#include <unistd.h>
using namespace Sailfish::Secrets;
namespace {
const QByteArray recordPrefix("MFV2:");
constexpr int vaultKeyBytes=32;
QByteArray sessionToken(const QByteArray& data){
    return data.startsWith(recordPrefix)?data.mid(recordPrefix.size()+vaultKeyBytes):data;
}
const QString plugin=QStringLiteral("org.sailfishos.secrets.plugin.encryptedstorage.sqlcipher");
bool uuid(const QString& s){return s.size()==36&&QRegularExpression(QStringLiteral("^[a-f0-9]{8}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{4}-[a-f0-9]{12}$")).match(s).hasMatch();}
bool isJournalPhase(const QString& phase)
{
    return phase=="creating"||phase=="saved"||phase=="removing"||phase=="revoked"||
        phase=="refreshing"||phase=="recovering";
}
void eraseBytes(QByteArray& b){b.detach();mf::wipe(b.data(),std::size_t(b.size()));b.clear();}
}
RememberedSession::RememberedSession(QObject* parent,bool background):QObject(parent),journal_(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)+QStringLiteral("/remembered-session-v1.ini"),QSettings::IniFormat),manager_(this),background_(background){
    deadline_.setSingleShot(true);continuation_.setInterval(150);
    connect(&deadline_,&QTimer::timeout,this,&RememberedSession::requestTimedOut);
    connect(&continuation_,&QTimer::timeout,this,&RememberedSession::advance);
    journal_.setFallbacksEnabled(false);
    const auto path=QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if(getuid()==0||getuid()!=geteuid()||path.isEmpty()||!QDir().mkpath(path)){tell(tr("Secure session storage unavailable."));return;}
    lock_.reset(new QLockFile(path+QStringLiteral("/remembered-session-v1.lock")));lock_->setStaleLockTime(0);
    foregroundLockPath_=path+QStringLiteral("/foreground-account.lock");
    if(!background_){
        foregroundLock_.reset(new QLockFile(foregroundLockPath_));
        foregroundLock_->setStaleLockTime(0);
    }
    QFile boot(QStringLiteral("/proc/sys/kernel/random/boot_id"));
    if(boot.open(QIODevice::ReadOnly))boot_=QString::fromLatin1(boot.read(128)).trimmed();
    reacquire();
}

bool RememberedSession::ownsJournal()const{return lock_&&lock_->isLocked();}

bool RememberedSession::pendingOnCurrentBoot() const
{
    const auto pending=accounts_.value(id_).toMap().value("pending").toString();
    return !pending.isEmpty()&&pending==boot_;
}

bool RememberedSession::canUnlockVault() const
{
    return !background_ && available_ && !busy() && hasRecord() && !pendingOnCurrentBoot() &&
        (phase_==QStringLiteral("saved") || phase_==QStringLiteral("removing") || phase_==QStringLiteral("revoked"));
}

QString RememberedSession::diagnosticState() const
{
    const auto phase = isJournalPhase(phase_) ? phase_ : QStringLiteral("none");
    return QStringLiteral("Secrets journal: %1 | phase: %2 | pending on this boot: %3 | app request active: %4")
        .arg(available_ ? QStringLiteral("available") : QStringLiteral("unavailable"),phase,
             pendingOnCurrentBoot() ? QStringLiteral("yes") : QStringLiteral("no"),
             busy() ? QStringLiteral("yes") : QStringLiteral("no"));
}

bool RememberedSession::foregroundWaiting()const
{
    if(foregroundLockPath_.isEmpty())return false;
    QLockFile probe(foregroundLockPath_);
    probe.setStaleLockTime(0);
    return !probe.tryLock(0);
}

bool RememberedSession::reacquire()
{
    waiting_=false;
    if(!lock_||!uuid(boot_))return false;
    if(foregroundLock_&&!foregroundLock_->isLocked()&&!foregroundLock_->tryLock(0)){
        waiting_=true;
        tell(tr("Another DriveFish M window is using the saved accounts."));
        return false;
    }
    releasing_=false;
    if(ownsJournal())return available_;
    if(!lock_->tryLock(0)){
        waiting_=!background_;
        if(waiting_)tell(tr("Waiting for unattended sync to finish its current operation."));
        return false;
    }
    return loadJournal();
}

bool RememberedSession::loadJournal()
{
    available_=false;
    journal_.sync();
    id_=journal_.value(QStringLiteral("id")).toString();
    phase_=journal_.value(QStringLiteral("phase")).toString();
    const auto pending=journal_.value(QStringLiteral("inflight-boot")).toString();
    accounts_=journal_.value(QStringLiteral("profiles")).toMap();
    nextNumber_=qBound(1,journal_.value(QStringLiteral("next-profile"),1).toInt(),1000000);
    if(journal_.status()!=QSettings::NoError||accounts_.size()>32||
       (!id_.isEmpty()&&(!uuid(id_)||!isJournalPhase(phase_)))||
       (id_.isEmpty()&&(!phase_.isEmpty()||!pending.isEmpty()))){
        tell(tr("Invalid saved-account recovery metadata."));
        return false;
    }
    if(!id_.isEmpty()&&!accounts_.contains(id_)){
        if(accounts_.size()>=32)return false;
        accounts_.insert(id_,QVariantMap{{"phase",phase_},{"pending",pending},{"number",nextNumber_++}});
    }
    for(auto profile=accounts_.begin();profile!=accounts_.end();++profile){
        const auto row=profile.value().toMap();
        const auto state=row.value("phase").toString();
        const auto bootId=row.value("pending").toString();
        if(!uuid(profile.key())||!isJournalPhase(state)||(!bootId.isEmpty()&&!uuid(bootId))||
           row.value("number").toInt()<1||row.value("number").toInt()>1000000||row.value("label").toString().size()>48){
            tell(tr("Invalid saved-account recovery metadata."));
            return false;
        }
        nextNumber_=qMax(nextNumber_,row.value("number").toInt()+1);
    }
    message_.clear();
    available_=true;
    if(id_.isEmpty())return true;
    const auto selected=accounts_.value(id_).toMap();
    phase_=selected.value("phase").toString();
    const auto inflight=selected.value("pending").toString();
    if(pendingOnCurrentBoot()){
        tell(tr("The selected account has a secure storage operation pending recovery.") + QLatin1Char(' ') +
             tr("Secure storage did not confirm the change. Restart the phone before recovery."));
        return true;
    }
    // A background run is read-only. The GUI handles journal recovery.
    if(!background_){
        if(phase_=="refreshing"){
            if(!persist(QStringLiteral("saved"),false))return false;
        }else if(phase_=="recovering"){
            // An unconfirmed write must not re-enable use of the previous MEGA token.
            if(!persist(QStringLiteral("revoked"),false))return false;
        }else if(!inflight.isEmpty()){
            if(!persist(phase_=="saved"?phase_:QStringLiteral("removing"),false))return false;
        }
    }
    if(!canRestore())tell(tr("The saved account needs recovery."));
    return available_;
}

QVariantList RememberedSession::accounts()const
{
    QVariantList result;
    for(auto profile=accounts_.begin();profile!=accounts_.end();++profile){
        const auto row=profile.value().toMap();
        const auto label=row.value("label").toString();
        result.append(QVariantMap{{"id",profile.key()},
            {"label",label.isEmpty()?tr("Account %1").arg(row.value("number").toInt()):label},
            {"selected",profile.key()==id_},{"saved",row.value("phase")=="saved"}});
    }
    return result;
}

bool RememberedSession::canSelect(const QString& slot)const
{
    return !background_&&available_&&ownsJournal()&&!busy()&&
        (slot.isEmpty()||accounts_.contains(slot));
}

bool RememberedSession::select(const QString& slot)
{
    if(!canSelect(slot)||!foreground())return false;
    id_=slot;
    const auto row=accounts_.value(slot).toMap();
    phase_=row.value("phase").toString();
    if(!syncJournal())return false;
    loadJournal();
    emit changed();
    return available_;
}

bool RememberedSession::setLabel(const QString& slot,const QString& label)
{
    if(!canSelect(slot)||!foreground()||slot.isEmpty()||label.size()>48)return false;
    for(const auto ch:label)if(ch.category()==QChar::Other_Control||ch.category()==QChar::Other_Format)return false;
    auto row=accounts_.value(slot).toMap();
    row.insert(QStringLiteral("label"),label.trimmed());
    accounts_.insert(slot,row);
    const bool saved=syncJournal();
    emit changed();
    return saved;
}

bool RememberedSession::backgroundEnabled()const
{
    const auto row=accounts_.value(id_).toMap();
    return available_&&row.value("phase")=="saved"&&row.value("background").toBool();
}

bool RememberedSession::setBackgroundEnabled(bool enabled)
{
    if(background_||!foreground()||!canRestore())return false;
    auto row=accounts_.value(id_).toMap();
    row.insert(QStringLiteral("background"),enabled);
    accounts_.insert(id_,row);
    const bool saved=syncJournal();
    emit changed();
    return saved;
}

void RememberedSession::releaseForBackground()
{
    if(background_)return;
    releasing_=true;
    if(foregroundLock_&&foregroundLock_->isLocked())foregroundLock_->unlock();
    if(!request_)releaseJournal();
}

void RememberedSession::releaseJournal()
{
    if(!ownsJournal())return;
    available_=false;
    lock_->unlock();
    emit changed();
}
RememberedSession::~RememberedSession(){clearToken();continuation_.stop();deadline_.stop();if(request_){request_->disconnect(this);delete request_;request_=nullptr;}}
bool RememberedSession::foreground() const{
    return !background_&&getuid()!=0&&getuid()==geteuid()&&getgid()==getegid()&&
        QGuiApplication::applicationState()==Qt::ApplicationActive;
}
QString RememberedSession::collection() const{QString s=id_;s.remove(QLatin1Char('-'));return QStringLiteral("DFM")+s.left(28);}
void RememberedSession::tell(const QString& text){message_=text;emit changed();}
void RememberedSession::clearToken(){eraseBytes(token_);}
bool RememberedSession::syncJournal()
{
    if(!ownsJournal()||background_)return false;
    const auto row=accounts_.value(id_).toMap();
    if(id_.isEmpty()){
        journal_.remove(QStringLiteral("id"));
        journal_.remove(QStringLiteral("phase"));
        journal_.remove(QStringLiteral("inflight-boot"));
    }else{
        journal_.setValue(QStringLiteral("id"),id_);
        journal_.setValue(QStringLiteral("phase"),row.value("phase"));
        if(row.value("pending").toString().isEmpty())journal_.remove(QStringLiteral("inflight-boot"));
        else journal_.setValue(QStringLiteral("inflight-boot"),row.value("pending"));
    }
    journal_.setValue(QStringLiteral("profiles"),accounts_);
    journal_.setValue(QStringLiteral("next-profile"),nextNumber_);
    journal_.sync();
    if(journal_.status()!=QSettings::NoError){
        available_=false;
        clearToken();
        tell(tr("Cannot write the saved-account recovery journal."));
        return false;
    }
    return true;
}

bool RememberedSession::persist(const QString& phase,bool pending)
{
    phase_=phase;
    if(!id_.isEmpty()){
        auto row=accounts_.value(id_).toMap();
        if(!row.contains("number"))row.insert(QStringLiteral("number"),nextNumber_++);
        row.insert(QStringLiteral("phase"),phase_);
        row.insert(QStringLiteral("pending"),pending?boot_:QString());
        accounts_.insert(id_,row);
    }
    return syncJournal();
}
void RememberedSession::abandonRead()
{
    if (!reading_) return;
    deadline_.stop();
    auto* abandoned = request_;
    request_ = nullptr;
    reading_ = false;
    abandoned->disconnect(this);
    abandoned->deleteLater();
    clearToken();
}

void RememberedSession::requestTimedOut()
{
    if (!request_) return;
    if (reading_) {
        abandonRead();
        emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_READ_TIMEOUT"));
        tell(tr("Secure storage did not respond. Try the saved sign-in again."));
        return;
    }
    timedOut_=true;
    available_=false;
    clearToken();
    emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_MUTATION_TIMEOUT %1").arg(phase_));
    tell(tr("Secure storage did not confirm the change. Restart the phone before recovery."));
}

void RememberedSession::run(Request* r,bool mutating,Done done,bool deleting,bool silent,bool vaultOnly){
    const bool silentBackground=background_&&silent&&!mutating&&backgroundEnabled()&&ownsJournal();
    if(!available_||request_||(!foreground()&&!silentBackground)||!uuid(id_)||pendingOnCurrentBoot()||
       (mutating&&!persist(phase_,true))){
        r->deleteLater();clearToken();tell(tr("Secure storage request refused."));return;
    }
    request_=r;
    reading_=!mutating;
    timedOut_=false;
    r->setManager(&manager_);
    const auto epoch=epoch_;
    QPointer<Request> guard(r);
    auto finish=[this,r,guard,mutating,deleting,silent,vaultOnly,done,epoch]{
        if(!guard||request_!=r||r->status()!=Request::Finished)return;
        deadline_.stop();
        request_=nullptr;
        reading_=false;
        const auto result=r->result();
        const bool ok=result.code()==Result::Succeeded||(deleting&&result.errorCode()==Result::InvalidCollectionError);
        if (!timedOut_ && deleting && result.errorCode() == Result::PermissionsError) {
            // An explicit denial has a known outcome. Keep the profile and let
            // the user choose a fresh sign-in without waiting for another boot.
            const bool ownerMismatch = result.errorMessage().contains(
                QLatin1String("owned by a different application"), Qt::CaseInsensitive);
            emit diagnostic(ownerMismatch ? QStringLiteral("DRIVEFISH_SECRETS_DELETE_OWNER_MISMATCH")
                                          : QStringLiteral("DRIVEFISH_SECRETS_DELETE_PERMISSION_DENIED"));
            if (persist(phase_, false)) {
                tell(ownerMismatch
                    ? tr("Sailfish Secrets says this saved profile belongs to a different app identity. You can start a fresh sign-in.")
                    : tr("Sailfish Secrets denied permission to remove this profile. You can start a fresh sign-in."));
            }
        } else if(timedOut_||(mutating&&!ok)){
            emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_MUTATION_FAILED %1 %2")
                                .arg(phase_).arg(int(result.errorCode())));
            available_=false;clearToken();tell(tr("Secure storage outcome uncertain (service code %1). Restart the phone before recovery. Revoke uncertain remote sessions in the official client.").arg(int(result.errorCode())));
        }else if(!mutating&&!ok){
            clearToken();
            emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_READ_FAILED %1").arg(int(result.errorCode())));
            if (epoch == epoch_) {
                if (vaultOnly && (result.errorCode()==Result::InvalidCollectionError ||
                                  result.errorCode()==Result::InvalidSecretError)) {
                    emit diagnostic(QStringLiteral("DRIVEFISH_VAULT_KEY_MISSING"));
                    tell(tr("This saved sign-in has no offline storage key."));
                } else if (silent && (result.errorCode()==Result::CollectionIsLockedError ||
                               result.errorCode()==Result::OperationRequiresUserInteraction ||
                               result.errorCode()==Result::OperationRequiresSystemUserInteraction))
                    tell(tr("Retry the saved sign-in to authenticate."));
                else tell(tr("Secure storage could not unlock the saved sign-in (service code %1). You can retry.").arg(int(result.errorCode())));
            }
        }else if(!mutating||persist(phase_,false)){
            if (mutating) emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_MUTATION_OK %1").arg(phase_));
            done(true,epoch==epoch_);
        }
        r->deleteLater();
        if(releasing_&&!request_)releaseJournal();
        emit changed();
    };
    connect(r,&Request::statusChanged,this,finish,Qt::QueuedConnection);
    deadline_.start(silent ? 8000 : mutating ? 60000 : 35000);
    // Emit diagnostics after installing the handler. Finished may be reported
    // synchronously if the daemon is unavailable.
    if (mutating) emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_MUTATION_START %1").arg(phase_));
    else emit diagnostic(silent ? QStringLiteral("DRIVEFISH_SECRETS_READ_AUTO") :
                                  QStringLiteral("DRIVEFISH_SECRETS_READ_INTERACTIVE"));
    r->startRequest();
    QTimer::singleShot(0,r,finish);
    emit changed();
}
void RememberedSession::save(QByteArray& token){
    if(!canSave()||!foreground()||!mf::account::token(token.constData(),std::size_t(token.size()))){eraseBytes(token);tell(tr("Cannot remember this sign-in. A remote session may remain; revoke it in the official client."));return;}
    QByteArray key=OfflineVault::newKey();
    if(key.size()!=vaultKeyBytes){eraseBytes(key);eraseBytes(token);tell(tr("Cannot create protected storage."));return;}
    token_.reserve(recordPrefix.size()+key.size()+token.size());
    token_.append(recordPrefix).append(key).append(token);
    eraseBytes(key);eraseBytes(token);id_=QUuid::createUuid().toString().mid(1,36).toLower();
    if(!uuid(id_)||!persist(QStringLiteral("creating"),false)){clearToken();return;}
    auto* r=new CreateCollectionRequest(this);r->setCollectionName(collection());r->setAccessControlMode(SecretManager::OwnerOnlyMode);
    r->setCollectionLockType(CreateCollectionRequest::DeviceLock);r->setDeviceLockUnlockSemantic(SecretManager::DeviceLockKeepUnlocked);
    r->setStoragePluginName(plugin);r->setEncryptionPluginName(plugin);r->setUserInteractionMode(SecretManager::SystemInteraction);
    tell(tr("Preparing protected session storage…"));
    run(r,true,[this](bool,bool current){if(current&&!token_.isEmpty())defer(Write);else{clearToken();tell(tr("Storage creation interrupted. Remove the incomplete collection and revoke the remote session in the official client."));}});
}
void RememberedSession::refresh(QByteArray& token,const QByteArray& vaultKey)
{
    if (!canRefresh() || !foreground() || vaultKey.size() != vaultKeyBytes ||
        !mf::account::token(token.constData(),std::size_t(token.size()))) {
        eraseBytes(token);
        tell(tr("Could not update the saved sign-in. Unlock the existing offline storage first."));
        return;
    }
    token_.reserve(recordPrefix.size()+vaultKey.size()+token.size());
    token_.append(recordPrefix).append(vaultKey).append(token);
    eraseBytes(token);
    const auto change = phase_==QStringLiteral("saved") ? QStringLiteral("refreshing") : QStringLiteral("recovering");
    if (!persist(change,false)) return;
    tell(tr("Updating the saved sign-in…"));
    writeSecret();
}

void RememberedSession::writeSecret(){
    auto token=sessionToken(token_);
    const bool valid=token_.startsWith(recordPrefix)&&mf::account::token(token.constData(),std::size_t(token.size()));
    eraseBytes(token);
    if(!valid){clearToken();tell(tr("Session save interrupted."));return;}
    const bool refreshing = phase_ == QStringLiteral("refreshing") || phase_ == QStringLiteral("recovering");
    Secret secret{Secret::Identifier(id_,collection(),plugin)};secret.setData(token_);secret.setType(Secret::TypeBlob);
    auto* r=new StoreSecretRequest(this);r->setSecretStorageType(StoreSecretRequest::CollectionSecret);r->setEncryptionPluginName(SecretManager::DefaultEncryptionPluginName);
    r->setUserInteractionMode(SecretManager::SystemInteraction);r->setSecret(secret);
    run(r,true,[this,refreshing](bool,bool current){
        if(!persist(QStringLiteral("saved"),false))return;
        tell(refreshing ? tr("Saved sign-in updated.") : tr("Sign-in remembered."));
        if(current&&!token_.isEmpty())defer(Deliver);
        else clearToken();
    });
}
void RememberedSession::restore(bool interactive, bool offlineOnly)
{
    if (offlineOnly) {
        if (interactive && foreground() && canUnlockVault()) readSecret(true,true);
        return;
    }
    if(canRestore()&&(foreground()||(background_&&!interactive&&backgroundEnabled())))
        readSecret(interactive,false);
}
void RememberedSession::readSecret(bool interactive, bool offlineOnly){
    auto* r=new StoredSecretRequest(this);r->setIdentifier(Secret::Identifier(id_,collection(),plugin));
    r->setUserInteractionMode(interactive?SecretManager::SystemInteraction:SecretManager::PreventInteraction);
    tell(interactive ? tr("Opening secure storage. Complete the device prompt if asked.") :
                       tr("Opening secure storage…"));
    run(r,false,[this,r,offlineOnly](bool,bool current){
        if(!current){tell(tr("Unlock interrupted by locking the screen."));return;}
        token_=r->secret().data();
        const bool hasVaultKey = token_.startsWith(recordPrefix) &&
            token_.size() >= recordPrefix.size() + vaultKeyBytes;
        if (offlineOnly) {
            if (!hasVaultKey) {
                clearToken();
                emit diagnostic(QStringLiteral("DRIVEFISH_VAULT_KEY_MISSING"));
                tell(tr("This saved sign-in has no offline storage key."));
                return;
            }
            auto key = token_.mid(recordPrefix.size(), vaultKeyBytes);
            clearToken();
            token_.swap(key);
        } else if (!hasVaultKey && (token_.startsWith(recordPrefix) ||
                   !mf::account::token(token_.constData(),std::size_t(token_.size())))) {
            clearToken();
            tell(tr("The saved MEGA session is invalid. Choose Sign in with password."));
            return;
        }
        emit diagnostic(QStringLiteral("DRIVEFISH_SECRETS_READ_OK"));
        defer(offlineOnly ? DeliverOffline : DeliverSaved);
        if (!foreground()&&!background_) tell(tr("Return to DriveFish M to finish unlocking."));
    },false,!interactive,offlineOnly);
}

void RememberedSession::markRevoked()
{
    if (background_ || !ownsJournal() || !canRestore()) return;
    // The remote session has ended. Keep its record because it also holds the vault key.
    if (persist(QStringLiteral("revoked"),false)) tell(tr("The saved account needs recovery."));
}

void RememberedSession::erase(bool retryRemoval,std::function<bool()> removeCopies){
    // After device-code approval, retrying an earlier deletion for this same
    // slot is safe. InvalidCollectionError counts as deletion already done.
    if(!canErase(retryRemoval)||!foreground())return;
    if(!persist(QStringLiteral("removing"),false))return;
    deleteCollection(removeCopies);
}
void RememberedSession::deleteCollection(const std::function<bool()>& removeCopies){
    auto* r = new DeleteCollectionRequest(this);
    r->setStoragePluginName(plugin);
    r->setCollectionName(collection());
    r->setUserInteractionMode(SecretManager::SystemInteraction);
    run(r, true, [this, removeCopies](bool, bool current) {
        if (removeCopies && (!current || !foreground() || !removeCopies())) {
            // Keep the journal entry so the user can finish removing offline
            // copies after reconnecting storage or unlocking the phone.
            tell(tr("The saved credential was removed. Run cleanup again to finish removing the offline copies."));
            return;
        }
        accounts_.remove(id_);
        id_.clear();
        if (persist(QString(), false)) tell(tr("Saved sign-in removed from this device."));
    }, true);
}
void RememberedSession::defer(Deferred action){deferred_=action;age_.start();continuation_.start();emit changed();}
void RememberedSession::advance(){
    if(deferred_==None){continuation_.stop();return;}
    if(age_.elapsed()>=15000){invalidate();tell(tr("Secure storage continuation expired. Reopen DriveFish M to retry or recover."));return;}
    if((!foreground()&&!(background_&&deferred_==DeliverSaved&&backgroundEnabled()))||request_)return;
    const auto action=deferred_;deferred_=None;continuation_.stop();
    if(action==Write)writeSecret();
    else if (action == DeliverOffline) {
        QByteArray key;
        key.swap(token_);
        message_.clear();
        emit vaultKey(id_,key);
        eraseBytes(key);
    }
    else if(action==Deliver || action==DeliverSaved){
        QByteArray record;record.swap(token_);
        if(record.startsWith(recordPrefix)){
            auto key=record.mid(recordPrefix.size(),vaultKeyBytes);
            emit vaultKey(id_,key);eraseBytes(key);
        }
        auto token=sessionToken(record);
        eraseBytes(record);
        if (!mf::account::token(token.constData(),std::size_t(token.size()))) eraseBytes(token);
        message_.clear();
        emit restored(token);
        eraseBytes(token);
    }
    emit changed();
}
void RememberedSession::foregroundChanged(){if(deferred_!=None)advance();}
void RememberedSession::invalidate(){
    ++epoch_;
    const bool wasUnlocking = unlocking() || deferred_ == Deliver;
    abandonRead();
    clearToken();
    deferred_=None;
    continuation_.stop();
    if (wasUnlocking) tell(tr("Unlock interrupted. Try again with DriveFish M open and the screen unlocked."));
    else emit changed();
}
