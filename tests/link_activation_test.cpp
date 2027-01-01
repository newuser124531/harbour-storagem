#include "src/linkactivation.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QEventLoop>
#include <cassert>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    LinkActivation link;
    SharedLinkReceiver receiver(link);
    int rejected = 0;
    int activations = 0;
    bool expectingShare = false;
    QObject::connect(&receiver, &SharedLinkReceiver::rejected, [&]{ ++rejected; });
    QObject::connect(&link, &LinkActivation::activationRequested, [&](bool share){
        ++activations;
        expectingShare = share;
    });

    const auto canonical = QStringLiteral("https://mega.nz/file/abcdefgh");
    const auto browserUrl = QStringLiteral("https://mega.app/file/abcdefgh");
    const auto share = [&](const QString& mime, const QVariantMap& resource){
        receiver.share({{QStringLiteral("mimeType"), mime},
                        {QStringLiteral("resources"), QVariantList{resource}}});
    };

    assert(link.Open(QStringLiteral("mega://file/abcdefgh")));
    assert(link.Activate(true) && activations == 1 && expectingShare);
    assert(link.Activate(false) && activations == 2 && !expectingShare);
    assert(link.take() == canonical && link.pending().isEmpty());
    share(QStringLiteral("text/x-url"), {{QStringLiteral("type"), QStringLiteral("text/x-url")},
                                        {QStringLiteral("status"), browserUrl}});
    assert(link.take() == canonical);
    share(QStringLiteral("text/uri-list"), {{QStringLiteral("data"), QStringLiteral("# link\r\n") + browserUrl + QStringLiteral("\r\n")}});
    assert(link.take() == canonical);
    share(QStringLiteral("text/plain"), {{QStringLiteral("data"), browserUrl}});
    assert(link.take() == canonical);
    assert(rejected == 0);

    share(QStringLiteral("text/uri-list"), {{QStringLiteral("data"), browserUrl + QLatin1Char('\n') + canonical}});
    share(QStringLiteral("text/plain"), {{QStringLiteral("data"), QStringLiteral("https://mega.app.invalid/file/abcdefgh")}});
    share(QStringLiteral("image/jpeg"), {{QStringLiteral("data"), browserUrl}});
    assert(rejected == 3 && link.pending().isEmpty());

    // Run this path under dbus-run-session to exercise real D-Bus marshalling.
    if (app.arguments().contains(QStringLiteral("--session-bus"))) {
        activations = 0;
        auto server = QDBusConnection::sessionBus();
        const auto client = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("drivefish-test-client"));
        const auto service = QStringLiteral("io.github.newuser124531.StorageM");
        assert(server.registerObject(QStringLiteral("/links"), &link, QDBusConnection::ExportScriptableSlots));
        assert(server.registerObject(QStringLiteral("/share/importlink"), &receiver, QDBusConnection::ExportScriptableSlots));
        assert(server.registerService(service));

        const auto call = [&](const QString& path, const QString& interface, const QString& method, const QVariant& arg){
            auto message = QDBusMessage::createMethodCall(service, path, interface, method);
            message << arg;
            QDBusPendingCallWatcher watcher(client.asyncCall(message, 3000));
            QEventLoop loop;
            QObject::connect(&watcher, &QDBusPendingCallWatcher::finished, &loop, &QEventLoop::quit);
            if (!watcher.isFinished()) loop.exec();
            return watcher.reply();
        };
        auto reply = call(QStringLiteral("/links"), service + QStringLiteral(".Links"), QStringLiteral("Open"), browserUrl);
        assert(reply.type() == QDBusMessage::ReplyMessage && reply.arguments().value(0).toBool());
        reply = call(QStringLiteral("/links"), service + QStringLiteral(".Links"), QStringLiteral("Activate"), true);
        assert(reply.type() == QDBusMessage::ReplyMessage && reply.arguments().value(0).toBool());
        assert(activations == 1 && expectingShare);
        reply = call(QStringLiteral("/links"), service + QStringLiteral(".Links"), QStringLiteral("Activate"), false);
        assert(reply.type() == QDBusMessage::ReplyMessage && reply.arguments().value(0).toBool());
        assert(activations == 2 && !expectingShare);
        assert(link.take() == canonical);
        const QVariantMap resource{{QStringLiteral("type"), QStringLiteral("text/x-url")},
                                   {QStringLiteral("status"), browserUrl}};
        const QVariantMap configuration{{QStringLiteral("mimeType"), QStringLiteral("text/x-url")},
                                        {QStringLiteral("resources"), QVariantList{resource}}};
        reply = call(QStringLiteral("/share/importlink"), QStringLiteral("org.sailfishos.share"), QStringLiteral("share"), configuration);
        assert(reply.type() == QDBusMessage::ReplyMessage && link.take() == canonical);
    }
}
