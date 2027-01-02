#pragma once
#include <QObject>
#include <QDBusArgument>
#include <QDBusContext>
#include <QDBusError>
#include <QStringList>
#include <QVariantMap>
#include <QString>
#include "../sdk/worker/sharing.h"

class LinkActivation final : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface","io.github.newuser124531.StorageM.Links")
    Q_PROPERTY(QString pending READ pending NOTIFY pendingChanged)
public:
    QString pending()const{return pending_;}
    Q_INVOKABLE QString normalize(const QString& uri) const {
        if (uri.size() > 256) return {};
        return QString::fromStdString(mf::sharing::incomingPublicLink(uri.trimmed().toStdString()));
    }
    Q_INVOKABLE QString take(){
        const auto link=pending_;
        clear();
        return link;
    }
    void clear(){
        if(pending_.isEmpty())return;
        pending_.clear();
        emit pendingChanged();
    }
public slots:
#ifdef STORAGEM_STORE
    Q_SCRIPTABLE void ScheduledSync(const QVariantMap& arguments) {
        emit scheduledSyncRequested(arguments);
    }
#endif
    Q_SCRIPTABLE bool Activate(bool expectingShare) {
        emit activationRequested(expectingShare);
        return true;
    }

    Q_SCRIPTABLE bool Open(const QString& uri){
        const auto valid = normalize(uri);
        if (valid.isEmpty()) return false;
        pending_ = valid;
        emit pendingChanged();
        emit activated();
        return true;
    }
signals:
#ifdef STORAGEM_STORE
    void scheduledSyncRequested(const QVariantMap& arguments);
#endif
    void activationRequested(bool expectingShare);
    void pendingChanged();
    void activated();
private:
    QString pending_;
};

// Browser shares use the same Sailfish share call as plain text, with the URL
// in a status field. Keep that payload on the link route, separate from uploads.
class SharedLinkReceiver final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.sailfishos.share")
public:
    explicit SharedLinkReceiver(LinkActivation& activation) : activation_(activation) {}

public slots:
    Q_SCRIPTABLE void share(const QVariantMap& configuration) {
        const auto mime = configuration.value(QStringLiteral("mimeType")).toString();
        const auto resources = qdbus_cast<QVariantList>(configuration.value(QStringLiteral("resources")));
        if (resources.size() == 1 &&
            (mime == QLatin1String("text/x-url") || mime == QLatin1String("text/uri-list") ||
             mime == QLatin1String("text/plain"))) {
            const auto resource = qdbus_cast<QVariantMap>(resources.first());
            auto link = resource.value(QStringLiteral("data")).toString();
            if (link.isEmpty() && mime == QLatin1String("text/x-url") &&
                resource.value(QStringLiteral("type")).toString() == mime)
                link = resource.value(QStringLiteral("status")).toString();

            if (mime == QLatin1String("text/uri-list") && link.size() <= 4096) {
                QStringList urls;
                for (const auto& row : link.split(QLatin1Char('\n'), QString::SkipEmptyParts)) {
                    const auto trimmed = row.trimmed();
                    if (!trimmed.isEmpty() && !trimmed.startsWith(QLatin1Char('#'))) urls.append(trimmed);
                }
                link = urls.size() == 1 ? urls.first() : QString();
            }
            if (link.size() <= 4096 && activation_.Open(link.trimmed())) return;
        }
        emit rejected();
        if (calledFromDBus())
            sendErrorReply(QDBusError::InvalidArgs, QStringLiteral("Share one public MEGA link."));
    }

signals:
    void rejected();

private:
    LinkActivation& activation_;
};
