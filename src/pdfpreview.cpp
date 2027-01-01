#include "pdfpreview.h"

#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QThreadPool>
#include <QtConcurrentRun>
#include <cmath>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

namespace {
constexpr int maxSide = 2048;
constexpr int maxPageCount = 10000;
constexpr qint64 maxPdfBytes = 64 * 1024 * 1024;

QThreadPool* pdfPool()
{
    static QThreadPool pool;
    pool.setMaxThreadCount(1);
    return &pool;
}
}

mf::PdfFrame mf::renderPdfPage(const QString& path, int number, const QByteArray& password)
{
    PdfFrame result;
    const QFileInfo file(path);
    if (number < 0 || !file.isFile() || file.isSymLink() ||
        file.size() <= 0 || file.size() > maxPdfBytes) return result;

    auto* ctx = fz_new_context(nullptr, nullptr, 32 * 1024 * 1024);
    if (!ctx) return result;
    fz_set_warning_callback(ctx, [](void*, const char*) {}, nullptr);
    fz_set_error_callback(ctx, [](void*, const char*) {}, nullptr);

    const auto name = QFile::encodeName(path);
    pdf_document* doc = nullptr;
    fz_page* page = nullptr;
    fz_pixmap* pixmap = nullptr;
    fz_var(doc);
    fz_var(page);
    fz_var(pixmap);
    fz_try(ctx) {
        // Open as PDF only. Contents never become a process argument or executable script.
        doc = pdf_open_document(ctx, name.constData());
        auto* document = &doc->super;
        result.locked = fz_needs_password(ctx, document) &&
            (password.isEmpty() || !fz_authenticate_password(ctx, document, password.constData()));
        if (!result.locked) {
            const auto count = qMin(maxPageCount, fz_count_pages(ctx, document));
            if (number < count) {
                page = fz_load_page(ctx, document, number);
                const auto bounds = fz_bound_page(ctx, page);
                const float longest = qMax(bounds.x1 - bounds.x0, bounds.y1 - bounds.y0);
                if (std::isfinite(longest) && longest > 0 && !fz_is_empty_rect(bounds) &&
                    std::fabs(bounds.x0) < 1e7f && std::fabs(bounds.y0) < 1e7f &&
                    std::fabs(bounds.x1) < 1e7f && std::fabs(bounds.y1) < 1e7f) {
                    const float scale = qMin(8.0f, float(maxSide - 2) / longest);
                    pixmap = fz_new_pixmap_from_page(ctx, page, fz_scale(scale, scale),
                                                    fz_device_rgb(ctx), 0);
                    const auto width = fz_pixmap_width(ctx, pixmap);
                    const auto height = fz_pixmap_height(ctx, pixmap);
                    if (width > 0 && height > 0 && width <= maxSide && height <= maxSide &&
                        fz_pixmap_components(ctx, pixmap) == 3) {
                        result.image = QImage(fz_pixmap_samples(ctx, pixmap), width, height,
                                              fz_pixmap_stride(ctx, pixmap), QImage::Format_RGB888).copy();
                        result.pageCount = count;
                    }
                }
            }
        }
    }
    fz_always(ctx) {
        fz_drop_pixmap(ctx, pixmap);
        fz_drop_page(ctx, page);
        pdf_drop_document(ctx, doc);
    }
    fz_catch(ctx) {
        result = PdfFrame();
    }
    fz_drop_context(ctx);
    return result;
}

PdfPreview::PdfPreview(QQuickItem* parent) : QQuickPaintedItem(parent)
{
    connect(&render_, &QFutureWatcher<mf::PdfFrame>::finished, this, &PdfPreview::complete);
}

void PdfPreview::setSource(const QUrl& source)
{
    if (source == source_) return;
    source_ = source;
    password_.clear();
    frame_.pageCount = 0;
    emit sourceChanged();
    request();
}

void PdfPreview::setPage(int page)
{
    if (page < 0 || page == page_) return;
    page_ = page;
    emit pageChanged();
    request();
}

void PdfPreview::unlock(const QString& password)
{
    if (!locked() || password.isEmpty() || password.size() > 256 ||
        password.contains(QChar(0))) return;
    password_ = password.toUtf8();
    request();
}

qreal PdfPreview::aspect() const
{
    return frame_.image.isNull() ? 1.414 : qreal(frame_.image.height()) / frame_.image.width();
}

void PdfPreview::paint(QPainter* painter)
{
    if (frame_.image.isNull()) return;
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), frame_.image);
}

void PdfPreview::request()
{
    ++generation_;
    frame_.image = QImage();
    frame_.locked = false;
    if (!source_.isLocalFile()) frame_.pageCount = 0;
    failed_ = false;
    update();
    emit frameChanged();
    if (pending_) return;
    start();
}

void PdfPreview::start()
{
    if (!source_.isLocalFile()) return;
    rendering_ = generation_;
    pending_ = true;
    emit busyChanged();
    render_.setFuture(QtConcurrent::run(pdfPool(), mf::renderPdfPage, source_.toLocalFile(), page_, password_));
}

void PdfPreview::complete()
{
    pending_ = false;
    if (rendering_ == generation_) {
        frame_ = render_.result();
        failed_ = frame_.image.isNull() && !frame_.locked;
        update();
        emit frameChanged();
    }
    emit busyChanged();
    if (rendering_ != generation_) start();
}
