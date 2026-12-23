#include "devicecoderequest.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QUuid>

namespace {
const auto service = QStringLiteral("org.nemomobile.devicelock");
const auto interface = QStringLiteral("org.nemomobile.devicelock.Authenticator");
constexpr uint securityCode = 0x0001;

QDBusMessage call(const QString& method, const QVariantList& arguments)
{
    auto message = QDBusMessage::createMethodCall(service, QStringLiteral("/authenticator"), interface, method);
    message.setArguments(arguments);
    return message;
}
}

DeviceCodeRequest::DeviceCodeRequest(QObject* parent) : QObject(parent)
{
    timeout_.setSingleShot(true);
    connect(&timeout_, &QTimer::timeout, this, [this] {
        cancel();
        emit diagnostic(QStringLiteral("DRIVEFISH_DEVICE_CODE_TIMEOUT"));
        emit finished(false);
    });
}

DeviceCodeRequest::~DeviceCodeRequest()
{
    cancel();
}

void DeviceCodeRequest::start(const QString& prompt)
{
    auto bus = QDBusConnection::systemBus();
    auto nonce = QUuid::createUuid().toString();
    nonce.remove(QLatin1Char('-'));
    path_ = QStringLiteral("/org/nemomobile/devicelock/client/drivefishm/") + nonce.mid(1, 32);
    if (!bus.registerObject(path_, this, QDBusConnection::ExportScriptableSlots)) {
        path_.clear();
        emit diagnostic(QStringLiteral("DRIVEFISH_DEVICE_CODE_CALLBACK_REGISTRATION_FAILED"));
        emit finished(false);
        return;
    }
    timeout_.start(60000);
    auto* pending = new QDBusPendingCallWatcher(bus.asyncCall(call(QStringLiteral("RequestPermission"),
        { QVariant::fromValue(QDBusObjectPath(path_)), prompt, QVariantMap(), securityCode }), 5000), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher* reply) {
        reply->deleteLater();
        if (path_.isEmpty()) return;
        if (reply->isError()) {
            emit diagnostic(QStringLiteral("DRIVEFISH_DEVICE_CODE_DBUS_ERROR %1").arg(reply->error().name()));
            complete(false);
        } else {
            emit diagnostic(QStringLiteral("DRIVEFISH_DEVICE_CODE_AWAITING_CALLBACK"));
        }
    });
}

void DeviceCodeRequest::cancel()
{
    if (path_.isEmpty()) return;
    auto bus = QDBusConnection::systemBus();
    bus.asyncCall(call(QStringLiteral("Cancel"), { QVariant::fromValue(QDBusObjectPath(path_)) }), 2000);
    timeout_.stop();
    bus.unregisterObject(path_);
    path_.clear();
}

bool DeviceCodeRequest::fromAuthenticator() const
{
    if (path_.isEmpty() || !calledFromDBus()) return false;
    auto bus = QDBusConnection::systemBus();
    if (!bus.interface()) return false;
    const QDBusReply<QString> owner = bus.interface()->serviceOwner(service);
    return owner.isValid() && message().service() == owner.value();
}

void DeviceCodeRequest::complete(bool verified)
{
    timeout_.stop();
    QDBusConnection::systemBus().unregisterObject(path_);
    path_.clear();
    emit finished(verified);
}

void DeviceCodeRequest::PermissionGranted(uint method)
{
    if (!fromAuthenticator()) {
        emit diagnostic(QStringLiteral("DRIVEFISH_DEVICE_CODE_CALLBACK_SENDER_REJECTED"));
        return;
    }
    const bool verified = method == securityCode;
    emit diagnostic(verified ? QStringLiteral("DRIVEFISH_DEVICE_CODE_VERIFIED")
                             : QStringLiteral("DRIVEFISH_DEVICE_CODE_METHOD_REJECTED"));
    complete(verified);
}

void DeviceCodeRequest::Aborted()
{
    if (!fromAuthenticator()) return;
    emit diagnostic(QStringLiteral("DRIVEFISH_DEVICE_CODE_ABORTED"));
    complete(false);
}
