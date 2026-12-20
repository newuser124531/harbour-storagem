#pragma once
#include <QObject>
#include <QByteArray>
#include <QSettings>
#include <QLockFile>
#include <QTimer>
#include <QProcess>
#include <QElapsedTimer>
#include <QVariant>
#include <QStringList>
#include <functional>
#include <memory>
#include <Secrets/secretmanager.h>
#include <Secrets/request.h>

// Public synthetic session only. No credential fields or authenticated SDK IPC.
// QSettings holds ONLY a random collection ID and recovery phase/boot marker.
class AccountPreview : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(QString report READ report NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canBegin READ canBegin NOTIFY changed)
    Q_PROPERTY(bool canMfa READ canMfa NOTIFY changed)
    Q_PROPERTY(bool canSave READ canSave NOTIFY changed)
    Q_PROPERTY(bool canResume READ canResume NOTIFY changed)
    Q_PROPERTY(bool canLogout READ canLogout NOTIFY changed)
    Q_PROPERTY(bool canCleanup READ canCleanup NOTIFY changed)
    Q_PROPERTY(bool accountActive READ accountActive NOTIFY changed)
    Q_PROPERTY(bool canBrowse READ canBrowse NOTIFY changed)
    Q_PROPERTY(QString driveTitle READ driveTitle NOTIFY changed)
    Q_PROPERTY(QString driveRange READ driveRange NOTIFY changed)
    Q_PROPERTY(QVariantList driveEntries READ driveEntries NOTIFY changed)
    Q_PROPERTY(bool driveHasParent READ driveHasParent NOTIFY changed)
    Q_PROPERTY(bool driveHasPrevious READ driveHasPrevious NOTIFY changed)
    Q_PROPERTY(bool driveHasNext READ driveHasNext NOTIFY changed)
public:
    explicit AccountPreview(QObject *parent=nullptr);
    ~AccountPreview() override;
    QString state() const;
    QString report() const { return log_.join(QLatin1Char('\n')); }
    bool busy() const { return request_ || !expected_.isEmpty() || deferred_!=NoAction; }
    bool canBegin() const { return available_ && !busy() && phase_==Empty && !worker_; }
    bool canMfa() const { return available_ && !busy() && phase_==Mfa && worker_; }
    bool canSave() const { return available_ && !busy() && ((phase_==Token && worker_) || phase_==Created); }
    bool canResume() const { return available_ && !busy() && phase_==Saved && !worker_; }
    bool canLogout() const { return available_ && !busy() && phase_==Active && worker_; }
    bool canCleanup() const { return available_ && !busy() && !id_.isEmpty() && (phase_==Recovery || phase_==Saved || phase_==Created) && !worker_; }
    // Live access is independent of the public demo journal, but cannot
    // start during an outstanding demo operation.
    bool prepareLiveTrial();
    Q_INVOKABLE void begin();
    Q_INVOKABLE void mfa();
    Q_INVOKABLE void save();
    Q_INVOKABLE void resume();
    Q_INVOKABLE void logoutDemo();
    Q_INVOKABLE void cleanup();
    Q_INVOKABLE void copyReport();
    bool accountActive() const { return phase_==Active && worker_ && foreground(); }
    bool canBrowse() const { return accountActive() && !busy(); }
    QString driveTitle() const { return driveTitle_; }
    QString driveRange() const;
    QVariantList driveEntries() const { return driveEntries_; }
    bool driveHasParent() const { return !driveParent_.isEmpty() && driveParent_!=QStringLiteral("-"); }
    bool driveHasPrevious() const { return driveOffset_>0; }
    bool driveHasNext() const { return driveOffset_+driveEntries_.size()<driveTotal_; }
    Q_INVOKABLE void openDrive();
    Q_INVOKABLE void openFolder(const QString& id);
    Q_INVOKABLE void parentFolder();
    Q_INVOKABLE void previousPage();
    Q_INVOKABLE void nextPage();
signals:
    void changed();
private:
    using Request=Sailfish::Secrets::Request;
    using Done=std::function<void(bool)>;
    enum Phase { Empty, Mfa, Token, Created, Saved, ResumeReady, Active, Recovery, Blocked };
    enum Deferred { NoAction, StoreAfterCreate, RestoreAfterStorage };
    void append(const QString&);
    bool foreground() const;
    void initialiseJournal();
    bool persist(const QString &phase, bool pending);
    QString collection() const;
    void discover(Done done);
    void run(Request*, const QString&, bool mutating, Done, bool deleting=false);
    void createAndStore();
    void store();
    void readSaved();
    void removeSaved();
    void startWorker(const QByteArray& command, const QByteArray& expected);
    void send(const QByteArray& command, const QByteArray& expected, Done done);
    void stopWorker();
    void failWorker(const QString& reason);
    void receiveWorker(QProcess*,bool exited=false);
    void defer(Deferred action);
    void scheduleDeferred();
    void advanceDeferred();
    void expireDeferred();
    void listDrive(const QString& folder,int offset);
    bool acceptDriveReply(const QByteArray& reply);
    void clearDrive();
    void backgrounded();
    Phase phase_=Blocked;
    bool available_=false, plugin_=false, timedOut_=false, workerStarted_=false;
    Deferred deferred_=NoAction;
    QElapsedTimer deferredAge_;
    QTimer deferredTimer_, foregroundTimer_;
    QString id_, bootId_;
    QSettings journal_;
    std::unique_ptr<QLockFile> lock_;
    Sailfish::Secrets::SecretManager manager_;
    Request *request_=nullptr;
    QProcess *worker_=nullptr;
    QByteArray expected_, output_;
    Done workerDone_;
    QTimer workerTimer_, storageTimer_;
    QStringList log_;
    QVariantList driveEntries_;
    QString driveId_,driveParent_,driveTitle_,requestedFolder_;
    int driveOffset_=0,driveTotal_=0,requestedOffset_=0;
};
