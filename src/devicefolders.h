#pragma once

#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>

namespace deviceFolders {
inline QString cardRoot()
{
    const auto user = QFileInfo(QDir::homePath()).fileName();
    return user.isEmpty() ? QString() : QStringLiteral("/run/media/") + user;
}

inline bool inside(const QString& path, const QString& root)
{
    return !root.isEmpty() && (path == root || path.startsWith(root + QLatin1Char('/')));
}

inline QString cardMount(const QString& path)
{
    const auto root = cardRoot();
    if (root.isEmpty() || !path.startsWith(root + QLatin1Char('/'))) return {};
    const auto mount = root + QLatin1Char('/') + path.mid(root.size() + 1).section(QLatin1Char('/'), 0, 0);
    const QStorageInfo storage(mount);
    return storage.isValid() && storage.isReady() && storage.rootPath() == mount ? mount : QString();
}

// Keep the pickers inside user-visible data, and reject links and private application paths.
inline bool publicPath(const QString& path)
{
    const auto home = QFileInfo(QDir::homePath()).canonicalFilePath();
    const auto root = inside(path, home) ? home : cardMount(path);
    if (root.isEmpty()) return false;
    for (const auto& part : path.mid(root.size()).split(QLatin1Char('/')))
        if (part.startsWith(QLatin1Char('.'))) return false;
    return QFileInfo(path).canonicalFilePath() == path;
}
}
