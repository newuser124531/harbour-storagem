namespace {
bool cachedTreeIsCurrent(const QString& path)
{
    return QFile::exists(QDir(path).filePath(QString::fromLatin1(mf::progress::cachedTreeCurrent)));
}
}

void LiveAccount::clearRememberedTree()
{
    rememberedTreeTimer_.stop();
    rememberedTree_.reset();
    wipe(rememberedTreeToken_);
    rememberedTreeAccount_.clear();
}

void LiveAccount::watchReconnectCatchUp()
{
    if (!nodeCacheRestored_ || !cache_) return;
    const auto path = cache_->path();
    // If MEGA caught up before the first listing, that listing is already current.
    if (cachedTreeIsCurrent(path) || !reconnectWatcher_.addPath(path)) return;
    // The worker can signal between the first check and installing the watch.
    QTimer::singleShot(0, this, [this, path] { reconnectTreeCurrent(path); });
}

void LiveAccount::reconnectTreeCurrent(const QString& path)
{
    if (!cache_ || cache_->path() != path || !reconnectWatcher_.directories().contains(path) ||
        !cachedTreeIsCurrent(path)) return;
    reconnectWatcher_.removePath(path);
    reconnectRefreshPending_ = true;
    emit changed();
}

void LiveAccount::refreshAfterReconnect()
{
    if (!reconnectRefreshReady()) return;
    reconnectRefreshPending_ = false;
    refresh();
}

// The SSH helper requests one foreground trace through the app's config directory.
void LiveAccount::startReconnectTrace()
{
    finishReconnectTrace();
    const QDir directory(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
                         + QStringLiteral("/reconnect-debug"));
    struct stat info{};
    const auto path = QFile::encodeName(directory.path());
    if (lstat(path.constData(), &info) || !S_ISDIR(info.st_mode) ||
        info.st_uid != geteuid() || (info.st_mode & 0777) != 0700) return;
    QFile request(directory.filePath(QStringLiteral("request")));
    const QFileInfo requestInfo(request);
    if (!requestInfo.isFile() || requestInfo.isSymLink() || requestInfo.ownerId() != geteuid() ||
        requestInfo.size() != 5 || !request.open(QIODevice::ReadOnly)) return;
    const auto mode = request.read(5);
    request.close();
    if ((mode != "cold\n" && mode != "warm\n") || !request.remove()) return;

    const auto report = QFile::encodeName(directory.filePath(QStringLiteral("report")));
    const int fd = open(report.constData(), O_WRONLY | O_APPEND | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return;
    if (fstat(fd, &info) || !S_ISREG(info.st_mode) || info.st_uid != geteuid() ||
        (info.st_mode & 0777) != 0600 || info.st_nlink != 1 || info.st_size != 0 ||
        !reconnectTrace_.open(fd, QIODevice::WriteOnly, QFileDevice::AutoCloseHandle)) {
        close(fd);
        return;
    }
    bypassNodeCache_ = mode == "cold\n";
    reconnectSecretsMs_ = reconnectWorkerAt_ = 0;
    reconnectAccountAt_ = reconnectFolderAt_ = -1;
    reconnectTimingReceived_ = false;
    reconnectClock_.start();
    traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_TRACE_START %1").arg(QString::fromLatin1(mode.trimmed())));
}

void LiveAccount::traceReconnect(const QString& marker)
{
    if (!reconnectTrace_.isOpen()) return;
    reconnectTrace_.write(marker.toLatin1() + '\n');
    reconnectTrace_.flush();
    storageDiagnostic(marker);
}

void LiveAccount::finishReconnectTrace()
{
    if (!reconnectTrace_.isOpen()) return;
    traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_TRACE_DONE"));
    reconnectTrace_.close();
}

bool LiveAccount::readReconnectProgress()
{
    if (backgroundSyncMode() || !restoringSaved_ || savedTreeLoading_ || expected_ != LoginReply)
        return false;
    const QByteArray frame(mf::account::resumeAuthenticated);
    if (output_.size() < frame.size()) return frame.startsWith(output_);
    if (!output_.startsWith(frame)) return false;
    output_.remove(0, frame.size());
    savedTreeLoading_ = true;
    deadline_.start(mf::account::foregroundTreeDeadlineMs);
    status_.clear();
    storageStatus_ = tr("Signed in to MEGA. Loading your file tree…");
    if (reconnectClock_.isValid())
        traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_AUTHENTICATED_MS %1").arg(reconnectClock_.elapsed()));
    else emit changed();
    return output_.isEmpty();
}

// The worker emits this frame only on a traced reconnect. It contains elapsed
// milliseconds and is parsed separately from the authentication result.
bool LiveAccount::readReconnectTiming()
{
    if (!reconnectClock_.isValid() || !restoringSaved_ || expected_ != LoginReply) return false;
    const QByteArray prefix("RESUME-TIMING ");
    if (prefix.startsWith(output_)) return true;
    if (!output_.startsWith(prefix)) return false;
    const auto newline = output_.indexOf('\n');
    if (newline < 0 && output_.size() <= 32) return true;

    if (newline < 0 || newline > 31 || reconnectTimingReceived_) {
        stop(tr("Unexpected login reply."));
        return true;
    }
    const auto fields = output_.mid(prefix.size(), newline - prefix.size()).split(' ');
    if (fields.size() != 2) {
        stop(tr("Unexpected login reply."));
        return true;
    }
    bool loginOk = false, treeOk = false;
    const auto loginMs = fields.at(0).toInt(&loginOk);
    const auto treeMs = fields.at(1).toInt(&treeOk);
    if (!loginOk || !treeOk || loginMs < 0 || treeMs < 0 || loginMs > 35000 ||
        treeMs > mf::account::foregroundTreeDeadlineMs ||
        fields.at(0) != QByteArray::number(loginMs) || fields.at(1) != QByteArray::number(treeMs)) {
        stop(tr("Unexpected login reply."));
        return true;
    }
    reconnectTimingReceived_ = true;
    output_.remove(0, newline + 1);
    traceReconnect(QStringLiteral("DRIVEFISH_RECONNECT_MEGA_SESSION_MS %1 TREE_MS %2").arg(loginMs).arg(treeMs));
    return output_.isEmpty();
}

void LiveAccount::finishReconnect(bool ready)
{
    reconnectRootPending_ = false;
    bypassNodeCache_ = false;
    if (reconnectClock_.isValid()) {
        const auto total = reconnectClock_.elapsed();
        reconnectClock_.invalidate();
        traceReconnect(ready ? QStringLiteral("DRIVEFISH_RECONNECT_FIRST_FOLDER_MS %1 TOTAL_MS %2")
            .arg(total - reconnectFolderAt_).arg(total)
            : QStringLiteral("DRIVEFISH_RECONNECT_STOPPED_MS %1").arg(total));
    }
    if (!ready || nodeCacheContext_.isEmpty() || !cache_) {
        if (ready) traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_SAVE_SKIPPED CONTEXT_UNAVAILABLE"));
        finishReconnectTrace();
        return;
    }

    // Save after the first listing. Benchmarking never controls cache eligibility.
    const auto ram = cache_->path();
    QTimer::singleShot(1000, this, [this, ram] {
        if (!cache_ || cache_->path() != ram) return;
        if (!active() || screenOff_ || touchLocked_) {
            traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_SAVE_SKIPPED NOT_FOREGROUND"));
            finishReconnectTrace();
            return;
        }
        if (nodeCacheContext_.isEmpty() || !offline_.ready() || offline_.slot_ != remembered_.profile() ||
            accountIdentity_.isEmpty() || accountIdentity_ != nodeCacheAccount_ ||
            offline_.account() != accountIdentity_) {
            traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_SAVE_SKIPPED VAULT_OR_ACCOUNT_UNAVAILABLE"));
            finishReconnectTrace();
            return;
        }
        if (!offline_.startNodeCache(OfflineVault::NodeCacheTask::Save, ram, nodeCacheContext_)) {
            traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_SAVE_SKIPPED TASK_UNAVAILABLE"));
            finishReconnectTrace();
            return;
        }
        nodeCacheClock_.start();
        nodeCacheTimer_.start();
    });
}

void LiveAccount::pollNodeCache()
{
    OfflineVault::NodeCacheReport report;
    const auto result = offline_.finishNodeCache(report);
    if (result == OfflineVault::NodeCacheResult::Pending) return;
    const bool success = result == OfflineVault::NodeCacheResult::Complete;
    const auto elapsed = nodeCacheClock_.elapsed();
    nodeCacheTimer_.stop();
    if (nodeCacheRestoring_) {
        nodeCacheRestoring_ = false;
        nodeCacheRestored_ = success;
        traceReconnect(QStringLiteral("DRIVEFISH_NODE_CACHE_RESTORE_MS %1 STAGED %2 %3")
            .arg(elapsed).arg(success ? 1 : 0).arg(QString::fromLatin1(success ? "RESTORED" : report.reason)));
        launchWorker();
        return;
    }
    traceReconnect(success ? QStringLiteral("DRIVEFISH_NODE_CACHE_SAVED_MS %1 BYTES %2")
                               .arg(elapsed).arg(report.bytes)
                           : QStringLiteral("DRIVEFISH_NODE_CACHE_SAVE_SKIPPED %1 BYTES %2 SQLITE_CODE %3")
                               .arg(QString::fromLatin1(report.reason)).arg(report.bytes).arg(report.sqliteCode));
    finishReconnectTrace();
}
