#pragma once
#include <QObject>
#include <QByteArray>
#include <QSettings>
#include <QLockFile>
#include <QTimer>
#include <QVariantMap>
#include <QVariantList>
#include <QElapsedTimer>
#include <memory>
#include <functional>
#include <Secrets/secretmanager.h>
#include <Secrets/request.h>

// Each profile has its own Secrets collection and vault key. The journal
// stores local labels and recovery state, not MEGA credentials or identities.
class RememberedSession final : public QObject {
    Q_OBJECT
public:
    explicit RememberedSession(QObject* parent=nullptr,bool background=false);
    ~RememberedSession() override;
    bool busy() const { return request_ || deferred_!=None; }
    bool unlocking() const { return reading_ || deferred_ == DeliverOffline || deferred_ == DeliverSaved; }
    bool hasRecord() const { return !id_.isEmpty(); }
    bool canSave() const { return !background_ && available_ && !busy() && !hasRecord() && accounts_.size()<32; }
    bool canRestore() const { return available_ && !busy() && phase_==QStringLiteral("saved") && hasRecord() && !pendingOnCurrentBoot(); }
    bool canUnlockVault() const;
    bool canRefresh() const { return canUnlockVault(); }
    bool canErase(bool retryRemoval=false) const {
        return !background_ && available_ && ownsJournal() && !busy() && hasRecord() &&
            (!pendingOnCurrentBoot() || (retryRemoval && phase_ == QStringLiteral("removing")));
    }
    bool available() const { return available_; }
    QString message() const { return message_; }
    QString diagnosticState() const;
    QVariantList accounts() const;
    QString profile() const { return id_; }
    bool canSelect(const QString& slot) const;
    bool select(const QString& slot);
    bool setLabel(const QString& slot,const QString& label);
    bool backgroundEnabled() const;
    bool setBackgroundEnabled(bool enabled);
    bool reacquire();
    bool ownsJournal() const;
    bool foregroundWaiting() const;
    bool waitingForJournal() const{return waiting_;}
    void releaseForBackground();
    void save(QByteArray& token);
    void refresh(QByteArray& token,const QByteArray& vaultKey);
    bool ownsCollection(const QString& slot) const { return hasRecord() && id_ == slot; }
    void restore(bool interactive, bool offlineOnly=false);
    void markRevoked();
    bool removalPending() const { return phase_ == QStringLiteral("removing"); }
    void erase(bool retryRemoval=false, std::function<bool()> removeCopies={});
    void invalidate();
    void foregroundChanged();
signals:
    void changed();
    void diagnostic(const QString& message);
    // Direct, same-thread connection only. Receiver must not retain the array.
    void restored(const QByteArray& token);
    void vaultKey(const QString& collection, const QByteArray& key);
private:
    using Request=Sailfish::Secrets::Request;
    using Done=std::function<void(bool,bool)>;
    enum Deferred { None, Write, Deliver, DeliverSaved, DeliverOffline };
    bool foreground() const;
    bool pendingOnCurrentBoot() const;
    QString collection() const;
    bool loadJournal();
    void releaseJournal();
    bool syncJournal();
    bool persist(const QString& phase,bool pending);
    void tell(const QString& text);
    void run(Request* r,bool mutating,Done done,bool deleting=false,bool silent=false,bool vaultOnly=false);
    void requestTimedOut();
    void abandonRead();
    void writeSecret();
    void readSecret(bool interactive, bool offlineOnly);
    void deleteCollection(const std::function<bool()>& removeCopies);
    void defer(Deferred action);
    void advance();
    void clearToken();
    QSettings journal_;
    Sailfish::Secrets::SecretManager manager_;
    std::unique_ptr<QLockFile> lock_,foregroundLock_;
    QString foregroundLockPath_;
    QString id_,phase_,boot_,message_;
    QVariantMap accounts_;
    int nextNumber_=1;
    QByteArray token_;
    Request* request_=nullptr;
    QTimer deadline_,continuation_;
    QElapsedTimer age_;
    Deferred deferred_=None;
    const bool background_;
    bool available_=false,timedOut_=false,reading_=false,releasing_=false,waiting_=false;
    quint64 epoch_=0;
};
