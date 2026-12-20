#include "diagnostics.h"
#include <Secrets/plugininforequest.h>
#include <Secrets/plugininfo.h>
#include <Secrets/createcollectionrequest.h>
#include <Secrets/storesecretrequest.h>
#include <Secrets/storedsecretrequest.h>
#include <Secrets/deletecollectionrequest.h>
#include <Secrets/secret.h>
#include <Secrets/result.h>
#include <QClipboard>
#include <QGuiApplication>
#include <QNetworkRequest>
#include <QSslError>
#include <QSslSocket>
#include <QSysInfo>
#include <QDateTime>
#include <QUuid>
#include <QUrl>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QPointer>
#include <QProcessEnvironment>
#include <unistd.h>

using namespace Sailfish::Secrets;
namespace {
// Adapted from NordPassFish's public-fixture GUI storage laboratory.
// Separate namespace, no reuse or deletion of NordPassFish or legacy collections.
const QString journalKey = QStringLiteral("storage-lab/pending-fixture");
const QString pendingKey = QStringLiteral("storage-lab/in-flight-boot");
const QByteArray fixture("MGF-PUBLIC-GUI-AUTH-FIXTURE-V0012");
bool validUuid(const QString &s) {
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$"));
    return s.size() == 36 && pattern.match(s).hasMatch();
}
bool validFixture(const QString &s) {
    const QString prefix = QStringLiteral("megafish-lab-v0012-");
    return s.startsWith(prefix) && validUuid(s.mid(prefix.size()));
}
const QString sqlCipher = QStringLiteral("org.sailfishos.secrets.plugin.encryptedstorage.sqlcipher");
// Compile against the target's enum values; do not guess from numeric codes.
QString errorName(Result::ErrorCode code) {
    switch (code) {
#define ERROR_NAME(x) case Result::x: return QStringLiteral(#x)
    ERROR_NAME(NoError);
    ERROR_NAME(UnknownError);
    ERROR_NAME(SerializationError);
    ERROR_NAME(DaemonError);
    ERROR_NAME(DiscoveryError);
    ERROR_NAME(PermissionsError);
    ERROR_NAME(IncorrectAuthenticationCodeError);
    ERROR_NAME(AuthenticationTimeoutError);
    ERROR_NAME(OperationNotSupportedError);
    ERROR_NAME(OperationRequiresUserInteraction);
    ERROR_NAME(OperationRequiresApplicationUserInteraction);
    ERROR_NAME(OperationRequiresSystemUserInteraction);
    ERROR_NAME(SecretManagerNotInitializedError);
    ERROR_NAME(SecretsDaemonRequestPidError);
    ERROR_NAME(SecretsDaemonRequestQueueFullError);
    ERROR_NAME(SecretsDaemonLockedError);
    ERROR_NAME(SecretsDaemonNotLockedError);
    ERROR_NAME(SecretsPluginEncryptionError);
    ERROR_NAME(SecretsPluginDecryptionError);
    ERROR_NAME(SecretsPluginKeyDerivationError);
    ERROR_NAME(SecretsPluginIsLockedError);
    ERROR_NAME(InvalidSecretError);
    ERROR_NAME(InvalidSecretIdentifierError);
    ERROR_NAME(InvalidFilterError);
    ERROR_NAME(InvalidCollectionError);
    ERROR_NAME(InvalidExtensionPluginError);
    ERROR_NAME(InvalidApplicationIdError);
    ERROR_NAME(CollectionAlreadyExistsError);
    ERROR_NAME(SecretAlreadyExistsError);
    ERROR_NAME(CollectionIsLockedError);
    ERROR_NAME(CollectionIsBusyError);
    ERROR_NAME(DatabaseQueryError);
    ERROR_NAME(DatabaseTransactionError);
    ERROR_NAME(DatabaseError);
    ERROR_NAME(InteractionServiceUnknownError);
    ERROR_NAME(InteractionServiceUnavailableError);
    ERROR_NAME(InteractionServiceRequestInvalidError);
    ERROR_NAME(InteractionServiceRequestFailedError);
    ERROR_NAME(InteractionServiceRequestBusyError);
    ERROR_NAME(InteractionServiceResponseInvalidError);
    ERROR_NAME(InteractionViewUnavailableError);
    ERROR_NAME(InteractionViewRequestError);
    ERROR_NAME(InteractionViewParentError);
    ERROR_NAME(InteractionViewChildError);
    ERROR_NAME(InteractionViewError);
    ERROR_NAME(InteractionViewUserCanceledError);
#undef ERROR_NAME
    default: return QStringLiteral("UnmappedError");
    }
}
}

Diagnostics::Diagnostics(QObject *parent)
    : QObject(parent), manager_(this), networkManager_(this),
      journal_(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
               + QStringLiteral("/storage-lab-v0012.ini"), QSettings::IniFormat)
{
    status_ = tr("Ready");
    deadline_.setSingleShot(true);
    connect(&deadline_, &QTimer::timeout, this, [this] {
        if (!pending_) return;
        if (pending_->status() == Request::Finished) return;
        stop_ = true;
        timedOut_ = true;
        status_ = tr("Request timed out; awaiting service response");
        append(tr("TIMEOUT: outcome unknown. No overlapping request or automatic retry. If it remains pending, restart the phone before attempting fixture cleanup. Reopening alone cannot cancel a daemon request."));
    });
    append(QStringLiteral("MegaFish 0.0.4.2 | hardened SDK and storage diagnostics"));
    append(QStringLiteral("Qt %1 | CPU %2").arg(QString::fromLatin1(qVersion()), QSysInfo::currentCpuArchitecture()));
    append(QStringLiteral("MEGA SDK v10.22.0: hardened worker with synthetic self-test, offline initialisation and unauthenticated public request. No account access."));
    append(QStringLiteral("No account credentials or files are requested."));
    lockTimer_.setSingleShot(true);
    connect(&lockTimer_, &QTimer::timeout, this, [this] {
        if (!lockArmed_) return;
        lockArmed_ = false;
        status_ = tr("Ready");
        if (QGuiApplication::applicationState() == Qt::ApplicationActive) {
            append(tr("LOCK OBSERVATION INCONCLUSIVE: app was active when timer fired. No delayed read issued."));
            return;
        }
        noninteractiveRead(true);
        emit changed();
    });
    restoreJournal();
}

Diagnostics::~Diagnostics()
{
    deadline_.stop();
    lockTimer_.stop();
    // Destroy any outstanding request before the member SecretManager.
    // The daemon may still finish the operation; recovery remains explicit.
    const auto requests = findChildren<Request *>(QString(), Qt::FindDirectChildrenOnly);
    for (auto *request : requests) { request->disconnect(this); delete request; }
    if (network_) { network_->disconnect(this); network_->abort(); }
    if (sdkProcess_) { sdkProcess_->disconnect(this); sdkProcess_->kill(); delete sdkProcess_; sdkProcess_ = nullptr; }
}

void Diagnostics::append(const QString &text)
{
    // Fixed messages, platform/plugin information and symbolic/numeric error codes.
    // No raw daemon errors, payloads, paths, credentials or private identifiers.
    lines_.append(QDateTime::currentDateTimeUtc().toString(QStringLiteral("HH:mm:ss'Z' ")) + text);
    while (lines_.size() > 100) lines_.removeFirst();
    emit changed();
}

bool Diagnostics::foreground() const
{
    return getuid() != 0 && geteuid() != 0 && QGuiApplication::applicationState() == Qt::ApplicationActive;
}

void Diagnostics::restoreJournal()
{
    if (getuid() == 0 || geteuid() == 0) {
        step_ = InvalidJournal; append(tr("Root launch refused; use the normal application launcher.")); return;
    }
    journal_.setFallbacksEnabled(false);
    const QString configDir = QFileInfo(journal_.fileName()).absolutePath();
    if (QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation).isEmpty() || !QDir().mkpath(configDir)) {
        step_ = InvalidJournal;
        append(tr("Recovery directory unavailable; storage test disabled.")); return;
    }
    processLock_.reset(new QLockFile(configDir + QStringLiteral("/storage-lab-v0012.lock")));
    processLock_->setStaleLockTime(0);
    if (!processLock_->tryLock(0)) {
        step_ = InvalidJournal;
        append(tr("Recovery journal is locked; storage test disabled.")); return;
    }
    QFile boot(QStringLiteral("/proc/sys/kernel/random/boot_id"));
    if (boot.open(QIODevice::ReadOnly)) bootId_ = QString::fromLatin1(boot.readAll()).trimmed();
    journal_.sync();
    fixtureId_ = journal_.value(journalKey).toString();
    const QString inFlight = journal_.value(pendingKey).toString();
    if (!validUuid(bootId_) || journal_.status() != QSettings::NoError ||
        (!fixtureId_.isEmpty() && !validFixture(fixtureId_)) ||
        (!inFlight.isEmpty() && (!validUuid(inFlight) || !validFixture(fixtureId_)))) {
        step_ = InvalidJournal;
        append(tr("Invalid or inaccessible recovery metadata or boot identity; storage test disabled.")); return;
    }
    if (inFlight == bootId_) {
        step_ = Recovery; restartBlocked_ = true;
        append(tr("Earlier request outcome unknown. Restart the phone before cleanup; reopening alone is insufficient."));
    } else if (!fixtureId_.isEmpty()) {
        step_ = Recovery;
        append(tr("Earlier fixture may remain. Only exact-fixture cleanup is offered."));
    } else append(tr("Recovery journal ready. No storage operation has been made."));
}

QString Diagnostics::collectionName() const
{
    if (!validFixture(fixtureId_)) return QString();
    return QStringLiteral("MGF") + QString::fromLatin1(
        QCryptographicHash::hash(fixtureId_.toUtf8(), QCryptographicHash::Sha256).toHex().left(28));
}

bool Diagnostics::canAdvance() const
{
    return !restartBlocked_ && !busy() && (step_ == New || step_ == Created || step_ == Stored);
}

bool Diagnostics::canCleanup() const
{
    return !restartBlocked_ && !busy() && step_ != InvalidJournal && validFixture(fixtureId_);
}

bool Diagnostics::canProbeLock() const
{
    return !busy() && !restartBlocked_ && !lockProbeUsed_ && step_ == Stored
        && validFixture(fixtureId_) && storagePlugin_ == sqlCipher;
}

QString Diagnostics::nextAction() const
{
    switch (step_) {
    case New: return tr("1. Create test collection");
    case Created: return tr("2. Store public fixture");
    case Stored: return tr("3. Read public fixture");
    case Verified: return tr("Read verified; remove fixture below");
    case Recovery: return restartBlocked_ ? tr("Restart phone before cleanup") : tr("Cleanup required");
    case InvalidJournal: return tr("Storage test unavailable");
    }
    return tr("Storage test unavailable");
}

bool Diagnostics::beginFixture()
{
    if (step_ != New || !fixtureId_.isEmpty()) return false;
    lockProbeUsed_ = false;
    fixtureId_ = QStringLiteral("megafish-lab-v0012-") + QUuid::createUuid().toString().mid(1, 36).toLower();
    if (!validFixture(fixtureId_)) { step_ = InvalidJournal; append(tr("Fixture identifier invalid.")); return false; }
    journal_.setValue(journalKey, fixtureId_);
    journal_.sync();
    if (journal_.status() != QSettings::NoError) {
        step_ = InvalidJournal; append(tr("Cannot persist fixture metadata; no request made.")); return false;
    }
    step_ = Recovery; // creation must complete before advancing
    append(tr("Generated a unique 31-character alphanumeric collection name."));
    return true;
}

void Diagnostics::clearFixture(bool deleted)
{
    const bool fullCycle = step_ == Verified;
    journal_.remove(journalKey);
    journal_.sync();
    if (journal_.status() != QSettings::NoError) {
        step_ = InvalidJournal; append(tr("Cannot clear fixture journal; no further storage operation.")); return;
    }
    fixtureId_.clear(); step_ = New;
    if (deleted && fullCycle) append(tr("ROUND TRIP: PASS (create, store, read, compare, remove). Lock observation must be assessed separately."));
    else if (deleted) append(tr("Fixture deleted; no complete round-trip pass claimed."));
    else append(tr("Collection absent; journal cleared. No successful deletion or round-trip claimed."));
}

void Diagnostics::run(Request *request, const QString &stage, Done done, bool fixtureRequest, bool deleting, bool lockObservation, bool delayedObservation)
{
    if (busy()) { request->deleteLater(); return; }
    if (fixtureRequest) {
        // Only the fixed delayed read may run outside the foreground, and it
        // must be noninteractive. App inactivity is NOT evidence of lock state.
        const bool allowedContext = delayedObservation
            ? (lockObservation && !deleting && getuid() != 0 && geteuid() != 0
               && step_ == Stored && QGuiApplication::applicationState() != Qt::ApplicationActive)
            : foreground();
        if (!allowedContext || restartBlocked_ || step_ == InvalidJournal || !validFixture(fixtureId_) || !validUuid(bootId_)) {
            request->deleteLater(); append(tr("Fixture operation refused by foreground or recovery guard.")); return;
        }
        journal_.setValue(pendingKey, bootId_);
        journal_.sync();
        if (journal_.status() != QSettings::NoError) {
            request->deleteLater(); step_ = InvalidJournal;
            append(tr("Cannot persist request marker; no request dispatched.")); return;
        }
    }
    pending_ = request; stop_ = false; timedOut_ = false; status_ = stage;
    request->setManager(&manager_);
    const QPointer<Request> guard(request);
    auto finish = [this, request, guard, stage, done, fixtureRequest, deleting, lockObservation] {
        if (!guard || pending_ != request || request->status() != Request::Finished) return;
        deadline_.stop();
        const auto result = request->result();
        const bool success = result.code() == Result::Succeeded;
        const bool stopped = stop_;
        const bool absent = deleting && result.code() == Result::Failed && result.errorCode() == Result::InvalidCollectionError;
        const bool lockedDenial = lockObservation && result.code() == Result::Failed
            && result.errorCode() == Result::CollectionIsLockedError;
        pending_ = nullptr; stop_ = false; timedOut_ = false;
        status_ = stopped ? tr("Sequence stopped") : (success || lockedDenial ? tr("Ready") : tr("Request failed"));
        append(QStringLiteral("%1: %2 (%3, service code %4)%5")
                   .arg(stage, success ? QStringLiteral("PASS") : (lockedDenial ? QStringLiteral("LOCKED_DENIAL") : QStringLiteral("FAIL")))
                   .arg(errorName(result.errorCode())).arg(int(result.errorCode()))
                   .arg(stopped ? QStringLiteral("; late/stopped result") : QString()));
        if (fixtureRequest && !success && !absent && !lockedDenial) {
            // Match NordPassFish 0.0.8's conservative recovery policy.
            // Even a Finished transport error is not proof of daemon cancellation.
            step_ = Recovery; restartBlocked_ = true;
            append(tr("Request failed; outcome may be unknown. Restart the phone before exact-fixture cleanup."));
        } else if (fixtureRequest) {
            journal_.remove(pendingKey);
            journal_.sync();
            if (journal_.status() != QSettings::NoError) {
                step_ = InvalidJournal; append(tr("Cannot clear request marker; no further storage operation."));
            } else if (stopped) {
                step_ = Recovery;
                if (deleting) clearFixture(success);
                else append(tr("Late completion; no advancement. Exact-fixture cleanup is available."));
            } else if (deleting) clearFixture(success);
            else done(success);
        } else if (!stopped) done(success);
        request->deleteLater(); emit changed();
    };
    connect(request, &Request::statusChanged, this, finish, Qt::QueuedConnection);
    append(stage + QStringLiteral(": started"));
    deadline_.start(60000);
    request->startRequest();
    QTimer::singleShot(0, request, finish);
}

void Diagnostics::discoverPlugin(Done done)
{
    storagePlugin_.clear();
    append(QStringLiteral("Secrets manager connected: %1").arg(manager_.isInitialized() ? QStringLiteral("yes") : QStringLiteral("no")));
    append(QStringLiteral("Default encrypted plugin alias: %1").arg(SecretManager::DefaultEncryptedStoragePluginName));
    auto *req = new PluginInfoRequest(this);
    run(req, tr("Discover secure-storage plugins"), [this, req, done](bool ok) {
        if (!ok) { done(false); return; }
        const auto encrypted = req->encryptedStoragePlugins();
        const auto authentication = req->authenticationPlugins();
        append(QStringLiteral("Encrypted storage plugins: %1; authentication plugins: %2")
                   .arg(encrypted.size()).arg(authentication.size()));
        for (const auto &info : encrypted) {
            append(QStringLiteral("Encrypted plugin: %1 | version %2 | flags %3")
                       .arg(info.name()).arg(info.version()).arg(int(info.statusFlags())));
            // Only use the documented platform SQLCipher backend when advertised.
            // Do not substitute a different plugin or silently weaken protection.
            if (info.name() == sqlCipher) storagePlugin_ = info.name();
        }
        for (const auto &info : authentication) {
            append(QStringLiteral("Authentication plugin: %1 | version %2 | flags %3")
                       .arg(info.name()).arg(info.version()).arg(int(info.statusFlags())));
        }
        if (storagePlugin_.isEmpty()) {
            append(tr("BLOCKED: documented SQLCipher backend not advertised. No storage operation attempted."));
            done(false);
        } else {
            append(QStringLiteral("Selected encrypted plugin: %1 (explicit name)").arg(storagePlugin_));
            done(true);
        }
    });
}

void Diagnostics::inspectSecrets()
{
    if (busy()) return;
    discoverPlugin([this](bool ok) {
        if (ok) append(tr("Discovery passed; authenticated storage remains unverified."));
    });
}

void Diagnostics::testStorage()
{
    if (!canAdvance() || !foreground()) return;
    if (storagePlugin_ != sqlCipher) {
        append(tr("Discover and confirm the advertised SQLCipher plugin first.")); return;
    }
    if (step_ == New) { if (beginFixture()) createCollection(); }
    else if (step_ == Created) store();
    else if (step_ == Stored) retrieve();
}

void Diagnostics::createCollection()
{
    auto *req = new CreateCollectionRequest(this);
    req->setCollectionName(collectionName());
    req->setAccessControlMode(SecretManager::OwnerOnlyMode);
    req->setCollectionLockType(CreateCollectionRequest::DeviceLock);
    req->setDeviceLockUnlockSemantic(SecretManager::DeviceLockRelock);
    req->setStoragePluginName(storagePlugin_);
    req->setEncryptionPluginName(storagePlugin_);
    req->setUserInteractionMode(SecretManager::SystemInteraction);
    run(req, tr("Create device-lock encrypted collection"), [this](bool ok) {
        if (ok) { step_ = Created; append(tr("Collection created. Tap Store public fixture.")); }
    }, true);
}

void Diagnostics::store()
{
    Secret secret{Secret::Identifier(fixtureId_, collectionName(), storagePlugin_)};
    secret.setData(fixture); secret.setType(Secret::TypeBlob);
    auto *req = new StoreSecretRequest(this);
    req->setSecretStorageType(StoreSecretRequest::CollectionSecret);
    req->setEncryptionPluginName(SecretManager::DefaultEncryptionPluginName);
    req->setUserInteractionMode(SecretManager::SystemInteraction);
    req->setSecret(secret);
    run(req, tr("Store public fixture"), [this](bool ok) {
        if (ok) { step_ = Stored; append(tr("Fixture stored. Tap Read public fixture.")); }
    }, true);
}

void Diagnostics::retrieve()
{
    auto *req = new StoredSecretRequest(this);
    req->setIdentifier(Secret::Identifier(fixtureId_, collectionName(), storagePlugin_));
    req->setUserInteractionMode(SecretManager::SystemInteraction);
    run(req, tr("Read public fixture"), [this, req](bool ok) {
        const bool match = ok && req->secret().data() == fixture;
        step_ = match ? Verified : Recovery;
        append(match ? tr("Sample comparison: PASS. Remove test collection.") : tr("Sample comparison: FAIL. Cleanup only."));
    }, true);
}

void Diagnostics::armLockProbe()
{
    if (!canProbeLock() || !foreground()) return;
    lockProbeUsed_ = true;
    append(tr("LOCK OBSERVATION: keep unlocked until ARMED. Only a generated public fixture will be read without interaction."));
    noninteractiveRead(false);
}

void Diagnostics::noninteractiveRead(bool delayed)
{
    if (busy() || !lockProbeUsed_ || restartBlocked_ || step_ != Stored
        || storagePlugin_ != sqlCipher || !validFixture(fixtureId_)) return;
    auto *req = new StoredSecretRequest(this);
    req->setIdentifier(Secret::Identifier(fixtureId_, collectionName(), storagePlugin_));
    req->setUserInteractionMode(SecretManager::PreventInteraction);
    const qint64 startMs = QDateTime::currentMSecsSinceEpoch();
    run(req, delayed ? tr("Delayed noninteractive read") : tr("Baseline noninteractive read"),
        [this, req, delayed, startMs](bool ok) {
            const bool match = ok && req->secret().data() == fixture;
            const bool denied = !ok && req->result().errorCode() == Result::CollectionIsLockedError;
            append(QStringLiteral("LOCK_OBSERVATION %1 start_ms=%2 end_ms=%3 outcome=%4")
                .arg(delayed ? QStringLiteral("DELAYED") : QStringLiteral("BASELINE"))
                .arg(startMs).arg(QDateTime::currentMSecsSinceEpoch())
                .arg(match ? QStringLiteral("MATCH") : (denied ? QStringLiteral("LOCKED_ERROR") : QStringLiteral("OTHER"))));
            if (!match && !denied) {
                step_ = Recovery;
                append(tr("Unexpected fixture comparison; cleanup only."));
                return;
            }
            if (!delayed && foreground()) {
                lockArmed_ = true;
                status_ = tr("ARMED: lock the phone now");
                lockTimer_.start(20000);
                append(tr("ARMED: lock the phone now, leave app open and stay locked until observer completes. One read scheduled in 20 seconds."));
            } else if (!delayed) {
                append(tr("LOCK OBSERVATION INCONCLUSIVE: baseline did not finish in foreground."));
            } else {
                append(tr("Compare the delayed interval with independent device-lock samples. App inactivity alone is not proof. Unlock, read normally and remove the fixture."));
            }
        }, true, false, true, delayed);
}

void Diagnostics::cleanup()
{
    auto *req = new DeleteCollectionRequest(this);
    req->setStoragePluginName(storagePlugin_);
    req->setCollectionName(collectionName());
    req->setUserInteractionMode(SecretManager::SystemInteraction);
    run(req, tr("Remove exact diagnostic collection"), [](bool) {}, true, true);
}

void Diagnostics::removeTestCollection()
{
    if (!canCleanup() || !foreground()) return;
    if (storagePlugin_ != sqlCipher) { append(tr("Discover storage plugins before cleanup.")); return; }
    cleanup();
}

void Diagnostics::stopSequence()
{
    if (!pending_ || stop_) return;
    stop_ = true;
    status_ = tr("Stopping after current request");
    append(tr("Stop requested. The active system operation is not cancelled; no next step will run."));
}

// The helper is a fixed native process with only three diagnostic modes.
// Process separation avoids mixing the two TLS ABIs, not same-user access.
void Diagnostics::testNativeSdk() { runSdk(HandleTest); }
void Diagnostics::initialiseNativeSdk() { runSdk(Initialise); }
void Diagnostics::testSdkPublicRequest() { runSdk(PublicRequest); }

void Diagnostics::runSdk(SdkMode mode)
{
    if (busy()) return;
    if (!foreground()) { append(tr("Native SDK: blocked outside the foreground normal-user app.")); return; }
    auto *process = new QProcess(this);
    sdkProcess_ = process;
    sdkMode_ = mode;
    sdkOutput_.clear();
    sdkTimedOut_ = false;
    sdkOutputRejected_ = false;
    status_ = tr("Running native SDK test");
    QProcessEnvironment environment;
    environment.insert(QStringLiteral("PATH"), QStringLiteral("/usr/bin:/bin"));
    environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process->setProcessEnvironment(environment);
    process->setWorkingDirectory(QStringLiteral("/"));
    process->setStandardErrorFile(QStringLiteral("/dev/null"));
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        collectSdkOutput(process);
    });
    connect(process, static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            this, [this, process, mode](int code, QProcess::ExitStatus exitStatus) {
        if (sdkProcess_ != process) return;
        collectSdkOutput(process);
        const QByteArray output = sdkOutput_.trimmed();
        if (sdkTimedOut_) finishSdk(process, tr("TIMEOUT (worker terminated)."));
        else if (sdkOutputRejected_) finishSdk(process, tr("FAIL (unexpected output length)."));
        else if (exitStatus != QProcess::NormalExit)
            finishSdk(process, tr("FAIL (worker crashed)."));
        else if (mode == PublicRequest && code == 5 && output == QByteArray("MEGAFISH STRICT PUBLIC TIMEOUT"))
            finishSdk(process, tr("PUBLIC REQUEST TIMEOUT (no completed SDK callback)."));
        else if (mode == PublicRequest && code == 6 && output.startsWith("MEGAFISH STRICT PUBLIC ERROR ")) {
            const QString value = QString::fromLatin1(output.mid(int(sizeof("MEGAFISH STRICT PUBLIC ERROR ") - 1)));
            const QRegularExpression pattern(QStringLiteral("^-?[0-9]{1,6}$"));
            if (pattern.match(value).hasMatch())
                finishSdk(process, tr("PUBLIC REQUEST FAIL (SDK error %1). No account access.").arg(value));
            else finishSdk(process, tr("FAIL (unexpected output)."));
        } else if (code != 0)
            finishSdk(process, QStringLiteral("FAIL (exit code %1). No raw SDK output retained.").arg(code));
        else if (mode == HandleTest && output == QByteArray("MEGAFISH AUTH SELFTEST PASS (synthetic backend only)"))
            finishSdk(process, tr("AUTH SELFTEST PASS (synthetic backend only; app child process)."));
        else if (mode == Initialise && output == QByteArray("MEGAFISH HARDENED INIT PASS"))
            finishSdk(process, tr("INITIALISATION PASS (constructed and destroyed a logged-out SDK instance)."));
        else if (mode == PublicRequest && output == QByteArray("MEGAFISH STRICT PUBLIC PASS"))
            finishSdk(process, tr("STRICT PUBLIC REQUEST PASS (getMiscFlags; no account access)."));
        else finishSdk(process, tr("FAIL (unexpected output)."));
    });
    // Qt 5.6 has the error signal (not the newer errorOccurred API).
    connect(process, static_cast<void (QProcess::*)(QProcess::ProcessError)>(&QProcess::error),
            this, [this, process](QProcess::ProcessError error) {
        if (sdkProcess_ != process) return;
        if (error == QProcess::FailedToStart)
            finishSdk(process, tr("FAIL (could not start packaged helper; check installation and Sailjail)."));
    });
    QStringList args;
    if (mode == HandleTest) args << QStringLiteral("--self-test");
    if (mode == Initialise) args << QStringLiteral("--initialise");
    if (mode == PublicRequest) args << QStringLiteral("--public-request");
    if (mode == PublicRequest) append(tr("Native SDK: starting one unauthenticated public request. No credentials or session."));
    else append(tr("Native SDK: starting fixed offline helper. No account or network request."));
    QTimer::singleShot(mode == PublicRequest ? 35000 : 15000, process, [this, process] {
        if (sdkProcess_ != process || process->state() == QProcess::NotRunning) return;
        sdkTimedOut_ = true;
        process->kill();
    });
    process->start(QStringLiteral("/usr/libexec/harbour-megafish/megafish-sdk-probe"), args, QIODevice::ReadOnly);
}

void Diagnostics::collectSdkOutput(QProcess *process)
{
    if (sdkProcess_ != process) return;
    const QByteArray bytes = process->readAllStandardOutput();
    if (sdkOutputRejected_) return;
    if (bytes.size() > 256 - sdkOutput_.size()) {
        sdkOutputRejected_ = true;
        sdkOutput_.clear();
        process->kill();
    } else sdkOutput_ += bytes;
}

void Diagnostics::finishSdk(QProcess *process, const QString &result)
{
    if (sdkProcess_ != process) return;
    sdkProcess_ = nullptr;
    sdkOutput_.clear();
    status_ = tr("Ready");
    process->disconnect(this);
    process->deleteLater();
    append(QStringLiteral("Native SDK: ") + result);
}

void Diagnostics::checkConnectivity()
{
    checkHttps(QStringLiteral("https://g.api.mega.co.nz/cs"), QStringLiteral("MEGA public API endpoint (Qt)"), true);
}

void Diagnostics::checkControlConnectivity()
{
    checkHttps(QStringLiteral("https://sailfishos.org/"), QStringLiteral("Sailfish website"));
}

void Diagnostics::checkHttps(const QString &url, const QString &label, bool get)
{
    if (busy()) return;
    append(QStringLiteral("Qt TLS: %1 | build: %2 | runtime: %3")
               .arg(QSslSocket::supportsSsl() ? QStringLiteral("available") : QStringLiteral("unavailable"))
               .arg(QSslSocket::sslLibraryBuildVersionString(), QSslSocket::sslLibraryVersionString()));
    if (!QSslSocket::supportsSsl()) { append(label + tr(": BLOCKED (Qt TLS unavailable).")); return; }
    status_ = tr("Checking HTTPS");
    QNetworkRequest request{QUrl(url)};
    request.setRawHeader("User-Agent", "MegaFish/0.0.2.1 diagnostic");
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
#elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
    request.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
#endif
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    network_ = get ? networkManager_.get(request) : networkManager_.head(request);
    auto *reply = network_;
    // Public GET only, without an API command or query string. Never keep the
    // response body. Bound the response size and abort oversized replies.
    reply->setReadBufferSize(16384);
    connect(reply, &QNetworkReply::readyRead, this, [reply] {
        const qint64 received = reply->property("bytesDiscarded").toLongLong() + reply->readAll().size();
        reply->setProperty("bytesDiscarded", received);
        if (received > 65536) { reply->setProperty("responseTooLarge", true); reply->abort(); }
    });
    connect(reply, &QNetworkReply::encrypted, this, [this, label] {
        append(label + tr(": TLS handshake completed."));
    });
    connect(reply, &QNetworkReply::sslErrors, this, [this, reply, label](const QList<QSslError> &errors) {
        QStringList codes;
        for (const auto &error : errors) codes.append(QString::number(int(error.error())));
        append(label + QStringLiteral(": rejected TLS errors: ") + codes.join(QStringLiteral(", ")));
        reply->setProperty("tlsRejected", true);
        reply->abort(); // Never ignore certificate errors.
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, label] {
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->property("tlsRejected").toBool()) append(label + tr(": FAIL (TLS certificate validation)."));
        else if (reply->property("responseTooLarge").toBool()) append(label + tr(": FAIL (response too large)."));
        else if (reply->property("timedOut").toBool()) append(label + tr(": TIMEOUT after 30 seconds."));
        else if (code >= 100 && code <= 599)
            append(label + QStringLiteral(": HTTPS RESPONSE (HTTP %1; network code %2). No account or SDK validation.").arg(code).arg(int(reply->error())));
        else append(label + QStringLiteral(": FAIL (network code %1; HTTP %2).").arg(int(reply->error())).arg(code));
        network_ = nullptr;
        status_ = tr("Ready");
        reply->deleteLater();
        emit changed();
    });
    QTimer::singleShot(30000, reply, [reply] {
        if (!reply->isFinished()) { reply->setProperty("timedOut", true); reply->abort(); }
    });
    append(label + tr(": HTTPS started (public endpoint, no account data)."));
}

void Diagnostics::copyReport()
{
    if (auto *clipboard = QGuiApplication::clipboard()) clipboard->setText(report());
}
