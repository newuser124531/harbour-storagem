#include "videopreview.h"
#include "mediaworkerprotocol.h"

#include <QCoreApplication>
#include <QPainter>
#include <QProcess>

#ifndef DRIVEFISH_MEDIA_WORKER_PATH
#define DRIVEFISH_MEDIA_WORKER_PATH "/usr/libexec/harbour-drivefish-for-mega/drivefish-media-worker"
#endif

VideoPreview::VideoPreview(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    startupTimer_.setSingleShot(true);
    connect(&startupTimer_, &QTimer::timeout, this, [this] { failedAttempt("startup-timeout"); });
}

VideoPreview::~VideoPreview()
{
    stop();
}

void VideoPreview::paint(QPainter* painter)
{
    QImage image;
    QSize aspect;
    {
        QMutexLocker lock(&frameLock_);
        image = frame_;
        aspect = displaySize_;
    }
    if (image.isNull()) return;
    const auto size = aspect.scaled(boundingRect().size().toSize(), Qt::KeepAspectRatio);
    painter->drawImage(QRectF((width() - size.width()) / 2, (height() - size.height()) / 2,
                             size.width(), size.height()), image);
}

void VideoPreview::stop()
{
    startupTimer_.stop();
    if (worker_) {
        auto* process = worker_;
        worker_ = nullptr;
        disconnect(process, nullptr, this, nullptr);
        process->closeWriteChannel();
        process->kill();
    }
    frameBytes_ = 0;
}

void VideoPreview::reset()
{
    stop();
    {
        QMutexLocker lock(&frameLock_);
        frame_ = QImage();
        displaySize_ = QSize();
    }
    failed_ = loading_ = playing_ = seekable_ = startedPlayback_ = false;
    position_ = duration_ = 0;
    update();
}

void VideoPreview::setSource(const QUrl& source)
{
    if (source_ == source) return;
    reset();
    source_ = source;
    emit sourceChanged();
    emit playbackChanged();
}

void VideoPreview::setVideo(bool video)
{
    if (video_ == video) return;
    reset();
    video_ = video;
    emit videoChanged();
    emit playbackChanged();
}

void VideoPreview::start(bool software)
{
    software_ = software;
    auto* process = new QProcess(QCoreApplication::instance());
    worker_ = process;
    process->setStandardErrorFile(QProcess::nullDevice());
    process->setProgram(QStringLiteral(DRIVEFISH_MEDIA_WORKER_PATH));
    const auto options = video_ ? (software ? "VIDEO SW " : "VIDEO AUTO ") : "AUDIO AUTO ";
    connect(process, &QProcess::started, this, [this, process, options] {
        process->write(options + source_.toEncoded() + '\n');
    });
    connect(process, &QProcess::readyReadStandardOutput, this, &VideoPreview::readWorker);
    const auto finished = static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished);
    connect(process, finished, process, &QObject::deleteLater);
    connect(process, finished, this, [this](int, QProcess::ExitStatus status) {
        failedAttempt(status == QProcess::CrashExit ? "worker-crashed" : "worker-exited");
    });
    const auto processError = static_cast<void (QProcess::*)(QProcess::ProcessError)>(&QProcess::error);
    connect(process, processError, process, [process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) process->deleteLater();
    });
    connect(process, processError, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) failedAttempt("worker-unavailable");
    });
    loading_ = true;
    startupTimer_.start(source_.isLocalFile() ? 15000 : 45000);
    qInfo("DRIVEFISH_MEDIA start kind=%s decoder=%s source=%s", video_ ? "video" : "audio",
          software ? "software" : "system", source_.isLocalFile() ? "local" : "stream");
    process->start();
    emit playbackChanged();
}

void VideoPreview::failedAttempt(const char* reason)
{
    const bool retry = software_ && !startedPlayback_;
    qWarning("DRIVEFISH_MEDIA failure reason=%s retry=%d", reason, int(retry));
    reset();
    if (retry) {
        start(false);
        return;
    }
    failed_ = true;
    emit playbackChanged();
}

void VideoPreview::play()
{
    if (source_.isEmpty() || failed_) return;
    if (!worker_) start(video_);
    else if (worker_->state() == QProcess::Running) worker_->write("PLAY\n");
}

void VideoPreview::pause()
{
    if (worker_ && worker_->state() == QProcess::Running) worker_->write("PAUSE\n");
}

void VideoPreview::seek(qint64 position)
{
    if (worker_ && seekable_)
        worker_->write("SEEK " + QByteArray::number(qBound(qint64(0), position, duration_)) + '\n');
}

void VideoPreview::readWorker()
{
    while (worker_) {
        if (frameBytes_) {
            if (worker_->bytesAvailable() < frameBytes_) return;
            const auto pixels = worker_->read(frameBytes_);
            if (pixels.size() != frameBytes_) { failedAttempt("worker-protocol"); return; }
            {
                QMutexLocker lock(&frameLock_);
                frame_ = QImage(reinterpret_cast<const uchar*>(pixels.constData()), frameWidth_,
                                frameHeight_, frameWidth_ * 4, QImage::Format_RGB32).copy();
                displaySize_ = QSize(displayWidth_, frameHeight_);
            }
            if (!startedPlayback_) qInfo("DRIVEFISH_MEDIA first-frame %dx%d", frameWidth_, frameHeight_);
            startedPlayback_ = true;
            startupTimer_.stop();
            if (loading_) {
                loading_ = false;
                emit playbackChanged();
            }
            frameBytes_ = 0;
            update();
            continue;
        }
        if (worker_->bytesAvailable() < mfmedia::HeaderSize) return;
        const auto header = worker_->read(mfmedia::HeaderSize);
        if (header.size() != mfmedia::HeaderSize || mfmedia::get(header.constData()) != mfmedia::Magic) {
            failedAttempt("worker-protocol");
            return;
        }
        const auto type = mfmedia::get(header.constData() + 4);
        const auto a = mfmedia::get(header.constData() + 8);
        const auto b = mfmedia::get(header.constData() + 12);
        const auto c = mfmedia::get(header.constData() + 16);
        const auto d = mfmedia::get(header.constData() + 20);
        if (type == mfmedia::Frame && video_ && a > 0 && a <= mfmedia::MaxEdge &&
            b > 0 && b <= mfmedia::MaxEdge && c > 0 && c <= mfmedia::MaxDisplayWidth && d == a * b * 4) {
            frameWidth_ = int(a);
            frameHeight_ = int(b);
            displayWidth_ = int(c);
            frameBytes_ = int(d);
        } else if (type == mfmedia::Status) {
            const bool loading = (a & mfmedia::Loading) || (video_ && !startedPlayback_);
            const bool playing = (a & mfmedia::Playing) && (!video_ || startedPlayback_);
            const bool seekable = a & mfmedia::Seekable;
            if (!video_ && (playing || (a & mfmedia::Ended))) {
                startedPlayback_ = true;
                startupTimer_.stop();
            }
            if (loading_ == loading && playing_ == playing && seekable_ == seekable && position_ == b && duration_ == c)
                continue;
            loading_ = loading;
            playing_ = playing;
            seekable_ = seekable;
            position_ = b;
            duration_ = c;
            emit playbackChanged();
        } else {
            const char* reason = "worker-protocol";
            if (type == mfmedia::Failure) {
                switch (a) {
                case mfmedia::InvalidSource: reason = "invalid-source"; break;
                case mfmedia::MissingBackend: reason = "backend-unavailable"; break;
                case mfmedia::PipelineError: reason = "decoder-error"; break;
                case mfmedia::NoVideoFrame: reason = "no-video-frame"; break;
                }
            }
            failedAttempt(reason);
            return;
        }
    }
}
