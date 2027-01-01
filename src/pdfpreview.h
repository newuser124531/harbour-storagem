#pragma once

#include <QFutureWatcher>
#include <QImage>
#include <QQuickPaintedItem>
#include <QUrl>

namespace mf {
struct PdfFrame {
    QImage image;
    int pageCount = 0;
    bool locked = false;
};

PdfFrame renderPdfPage(const QString& path, int page, const QByteArray& password);
}

class PdfPreview : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(int page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY frameChanged)
    Q_PROPERTY(qreal aspect READ aspect NOTIFY frameChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool failed READ failed NOTIFY frameChanged)
    Q_PROPERTY(bool locked READ locked NOTIFY frameChanged)

public:
    explicit PdfPreview(QQuickItem* parent = nullptr);
    QUrl source() const { return source_; }
    void setSource(const QUrl& source);
    int page() const { return page_; }
    void setPage(int page);
    Q_INVOKABLE void unlock(const QString& password);
    int pageCount() const { return frame_.pageCount; }
    qreal aspect() const;
    bool busy() const { return pending_; }
    bool failed() const { return failed_; }
    bool locked() const { return frame_.locked; }
    void paint(QPainter* painter) override;

signals:
    void sourceChanged();
    void pageChanged();
    void frameChanged();
    void busyChanged();

private:
    void request();
    void start();
    void complete();

    QUrl source_;
    QByteArray password_;
    int page_ = 0;
    bool pending_ = false;
    bool failed_ = false;
    quint64 generation_ = 0;
    quint64 rendering_ = 0;
    mf::PdfFrame frame_;
    QFutureWatcher<mf::PdfFrame> render_;
};
