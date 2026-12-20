#pragma once

#include <QImage>
#include <QMutex>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QUrl>

class QProcess;

class VideoPreview : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool video READ video WRITE setVideo NOTIFY videoChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY playbackChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY playbackChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playbackChanged)
    Q_PROPERTY(bool seekable READ seekable NOTIFY playbackChanged)
    Q_PROPERTY(qint64 position READ position NOTIFY playbackChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY playbackChanged)
public:
    explicit VideoPreview(QQuickItem* parent = nullptr);
    ~VideoPreview() override;
    void paint(QPainter* painter) override;
    QUrl source() const { return source_; }
    void setSource(const QUrl& source);
    bool video() const { return video_; }
    void setVideo(bool video);
    bool failed() const { return failed_; }
    bool loading() const { return loading_; }
    bool playing() const { return playing_; }
    bool seekable() const { return seekable_; }
    qint64 position() const { return position_; }
    qint64 duration() const { return duration_; }
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void seek(qint64 position);
signals:
    void sourceChanged();
    void videoChanged();
    void playbackChanged();
private:
    void start(bool software);
    void stop();
    void reset();
    void failedAttempt(const char* reason);
    void readWorker();
    QProcess* worker_ = nullptr;
    QTimer startupTimer_;
    QUrl source_;
    QMutex frameLock_;
    QImage frame_;
    QSize displaySize_;
    int frameWidth_ = 0, frameHeight_ = 0, displayWidth_ = 0, frameBytes_ = 0;
    bool video_ = true, software_ = false, startedPlayback_ = false;
    bool failed_ = false, loading_ = false, playing_ = false, seekable_ = false;
    qint64 position_ = 0, duration_ = 0;
};
