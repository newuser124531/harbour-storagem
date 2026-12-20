#pragma once
#include <QObject>
#include <QTimer>
#include <QProcess>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStringList>
#include <QByteArray>
#include <functional>
#include <QSettings>
#include <QLockFile>
#include <memory>
#include <Secrets/secretmanager.h>
#include <Secrets/request.h>

class Diagnostics : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString report READ report NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canStop READ canStop NOTIFY changed)
    Q_PROPERTY(bool canAdvance READ canAdvance NOTIFY changed)
    Q_PROPERTY(bool canCleanup READ canCleanup NOTIFY changed)
    Q_PROPERTY(bool canProbeLock READ canProbeLock NOTIFY changed)
    Q_PROPERTY(QString nextAction READ nextAction NOTIFY changed)
    Q_PROPERTY(bool requestTimedOut READ requestTimedOut NOTIFY changed)
public:
    explicit Diagnostics(QObject *parent = nullptr);
    ~Diagnostics() override;
    QString report() const { return lines_.join(QLatin1Char('\n')); }
    QString status() const { return status_; }
    bool busy() const { return pending_ != nullptr || network_ != nullptr || sdkProcess_ != nullptr || lockArmed_; }
    bool canStop() const { return pending_ && !stop_; }
    bool canAdvance() const;
    bool canCleanup() const;
    bool canProbeLock() const;
    QString nextAction() const;
    bool requestTimedOut() const { return timedOut_; }
    Q_INVOKABLE void inspectSecrets();
    Q_INVOKABLE void testStorage();
    Q_INVOKABLE void removeTestCollection();
    Q_INVOKABLE void testNativeSdk();
    Q_INVOKABLE void initialiseNativeSdk();
    Q_INVOKABLE void testSdkPublicRequest();
    Q_INVOKABLE void armLockProbe();
    Q_INVOKABLE void checkConnectivity();
    Q_INVOKABLE void checkControlConnectivity();
    Q_INVOKABLE void stopSequence();
    Q_INVOKABLE void copyReport();
signals:
    void changed();
private:
    using Request = Sailfish::Secrets::Request;
    using Done = std::function<void(bool)>;
    void append(const QString &text);
    void run(Request *request, const QString &stage, Done done, bool fixtureRequest = false, bool deleting = false, bool lockObservation = false, bool delayedObservation = false);
    void restoreJournal();
    bool foreground() const;
    QString collectionName() const;
    bool beginFixture();
    void clearFixture(bool deleted);
    void discoverPlugin(Done done);
    void checkHttps(const QString &url, const QString &label, bool get = false);
    enum SdkMode { HandleTest, Initialise, PublicRequest };
    void runSdk(SdkMode mode);
    void noninteractiveRead(bool delayed);
    void collectSdkOutput(QProcess *process);
    void finishSdk(QProcess *process, const QString &result);
    void createCollection();
    void store();
    void retrieve();
    void cleanup();
    Sailfish::Secrets::SecretManager manager_;
    QNetworkAccessManager networkManager_;
    Request *pending_ = nullptr;
    QNetworkReply *network_ = nullptr;
    QProcess *sdkProcess_ = nullptr;
    QByteArray sdkOutput_;
    bool sdkTimedOut_ = false;
    bool sdkOutputRejected_ = false;
    QTimer deadline_;
    QTimer lockTimer_;
    bool lockArmed_ = false;
    bool lockProbeUsed_ = false;
    SdkMode sdkMode_ = HandleTest;
    QStringList lines_;
    QString status_;
    enum Step { New, Created, Stored, Verified, Recovery, InvalidJournal };
    Step step_ = New;
    QSettings journal_;
    std::unique_ptr<QLockFile> processLock_;
    QString fixtureId_;
    QString bootId_;
    bool restartBlocked_ = false;
    bool timedOut_ = false;
    QString storagePlugin_;
    bool stop_ = false;
};
