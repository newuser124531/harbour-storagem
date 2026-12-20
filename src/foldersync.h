#pragma once

#include <QJsonObject>
#include <QJsonArray>
#include <QMap>
#include <QQueue>
#include <QSet>
#include <QString>

struct FolderSync {
    struct Place {
        QString cloud;
        QString relative;
    };

    struct Entry {
        QString handle;
        QString source;
        QByteArray localHash;
        quint64 bytes = 0;
        qint64 modified = 0;
        bool directory = false;
        bool ambiguous = false;
    };

    enum Action { None, Compare, Download, Upload, CheckUpload, CreateFolder, CreateRoot, TrashCloud };
    QString ruleId;
    QJsonObject rule, baseline;
    QString root;
    bool camera = false;
    bool uploadOnly = false;
    bool downloadOnly = false;
    bool completed = false;
    bool oneShot = false;
    bool interrupted = false;
    bool retryAmbiguousUploads = false;
    QJsonObject copyCheckpoint;
    QJsonArray activity;
    QJsonObject activityCounts;
    int activityBytes = 0;
    int activityOmitted = 0;
    QStringList exclusions;
    QQueue<Place> pendingFolders;
    Place current;
    QMap<QString, Entry> cloud, local;
    QStringList remaining;
    QSet<QString> seenFolders,localWatchPaths;
    int total = -1;
    int processed = 0;
    int transferred = 0;
    int conflicts = 0;
    Action action = None;
    QString name, relative;
    bool preserveLocal = false;
    bool preserveSibling = false;
    Entry localItem, cloudItem;
};
