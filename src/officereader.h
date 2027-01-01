#pragma once

#include <QString>
#include <QVariantList>
#include <QVector>

namespace mf {
constexpr int maxOfficePreviewBytes = 64 * 1024 * 1024;

struct OfficePreview {
    QString text;
    QString markup;
    QVariantList sheets;
    QVariantList charts;
    QVector<QByteArray> images;
    bool table = false;
    bool truncated = false;
};

bool supportsOfficePreview(const QString& suffix);
OfficePreview readOfficePreview(const QString& path);
}
