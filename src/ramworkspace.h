#pragma once

#include <QFile>
#include <QStorageInfo>
#include <QStringList>
#include <QTemporaryDir>
#include <linux/magic.h>
#include <memory>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>

namespace mf { namespace ram {
inline bool isPrivate(const QString& path)
{
    struct statfs fs{};
    struct stat info{};
    const auto name = QFile::encodeName(path);
    return !lstat(name.constData(), &info) && S_ISDIR(info.st_mode) && info.st_uid == geteuid() &&
        (info.st_mode & 0777) == 0700 && !statfs(name.constData(), &fs) && fs.f_type == TMPFS_MAGIC;
}

inline std::unique_ptr<QTemporaryDir> workspace(const QString& prefix, qint64 minimumBytes = 0,
                                                const QString& preferred = {})
{
    QStringList parents;
    if (!preferred.isEmpty() && isPrivate(preferred)) parents.append(preferred);
    parents << QStringLiteral("/run/user/%1").arg(qulonglong(geteuid()))
            << QStringLiteral("/dev/shm") << QStringLiteral("/tmp");
    for (const auto& parent : parents) {
        struct statfs fs{};
        struct stat info{};
        const auto name = QFile::encodeName(parent);
        if (statfs(name.constData(), &fs) || fs.f_type != TMPFS_MAGIC ||
            lstat(name.constData(), &info) || !S_ISDIR(info.st_mode) ||
            (info.st_uid != geteuid() && !(info.st_uid == 0 && (info.st_mode & S_ISVTX)))) continue;
        if (minimumBytes > 0 && QStorageInfo(parent).bytesAvailable() < minimumBytes) continue;
        std::unique_ptr<QTemporaryDir> candidate(new QTemporaryDir(parent + QLatin1Char('/') + prefix +
                                                                   QStringLiteral("-XXXXXX")));
        if (candidate->isValid() && isPrivate(candidate->path())) return candidate;
    }
    return {};
}
}}
