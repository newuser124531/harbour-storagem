#pragma once

#include <QString>

namespace mf {
constexpr int maxOfficePreviewBytes = 64 * 1024 * 1024;

struct OfficePreview {
    QString text;
    bool table = false;
    bool truncated = false;
};

bool supportsOfficePreview(const QString& suffix);
OfficePreview readOfficePreview(const QString& path);
}
