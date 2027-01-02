#pragma once

#include <QDateTime>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDebug>
#include <QSettings>
#include <QStandardPaths>
#include <QVector>

// Sailfish timed's public D-Bus event format. Only a one-shot, non-alarm
// event with a session-bus action is sent. No account data is sent to timed.
namespace closedSync {
struct Attributes { QMap<QString, QString> values; };
struct Credential { QString name; bool add = false; };
struct Button { Attributes attributes; uint snooze = 0; };
struct Action { uint flags = 0; Attributes attributes; QVector<Credential> credentials; };
struct Recurrence { qulonglong minutes = 0; uint hour = 0, day = 0, weekday = 0, month = 0, flags = 0; };
struct Event {
    int when = 0;
    uint year = 0, month = 0, day = 0, hour = 0, minute = 0;
    QString timezone;
    Attributes attributes;
    uint flags = 0;
    QVector<Button> buttons;
    QVector<Action> actions;
    QVector<Recurrence> recurrences;
    int maxSnoozes = 0, snoozeLength = 1;
    QVector<Credential> credentials;
};
}

Q_DECLARE_METATYPE(closedSync::Attributes)
Q_DECLARE_METATYPE(closedSync::Credential)
Q_DECLARE_METATYPE(closedSync::Button)
Q_DECLARE_METATYPE(closedSync::Action)
Q_DECLARE_METATYPE(closedSync::Recurrence)
Q_DECLARE_METATYPE(closedSync::Event)

namespace closedSync {
// timed uses a structure around each set of attributes, including empty sets.
inline QDBusArgument& operator<<(QDBusArgument& out, const Attributes& value)
{
    out.beginStructure();
    out << value.values;
    out.endStructure();
    return out;
}
inline const QDBusArgument& operator>>(const QDBusArgument& in, Attributes& value)
{
    in.beginStructure();
    in >> value.values;
    in.endStructure();
    return in;
}
inline QDBusArgument& operator<<(QDBusArgument& out, const Credential& value)
{
    out.beginStructure();
    out << value.name << value.add;
    out.endStructure();
    return out;
}
inline const QDBusArgument& operator>>(const QDBusArgument& in, Credential& value)
{
    in.beginStructure();
    in >> value.name >> value.add;
    in.endStructure();
    return in;
}
inline QDBusArgument& operator<<(QDBusArgument& out, const Button& value)
{
    out.beginStructure();
    out << value.attributes << value.snooze;
    out.endStructure();
    return out;
}
inline const QDBusArgument& operator>>(const QDBusArgument& in, Button& value)
{
    in.beginStructure();
    in >> value.attributes >> value.snooze;
    in.endStructure();
    return in;
}
inline QDBusArgument& operator<<(QDBusArgument& out, const Action& value)
{
    out.beginStructure();
    out << value.flags << value.attributes << value.credentials;
    out.endStructure();
    return out;
}
inline const QDBusArgument& operator>>(const QDBusArgument& in, Action& value)
{
    in.beginStructure();
    in >> value.flags >> value.attributes >> value.credentials;
    in.endStructure();
    return in;
}
inline QDBusArgument& operator<<(QDBusArgument& out, const Recurrence& value)
{
    out.beginStructure();
    out << value.minutes << value.hour << value.day << value.weekday << value.month << value.flags;
    out.endStructure();
    return out;
}
inline const QDBusArgument& operator>>(const QDBusArgument& in, Recurrence& value)
{
    in.beginStructure();
    in >> value.minutes >> value.hour >> value.day >> value.weekday >> value.month >> value.flags;
    in.endStructure();
    return in;
}
inline QDBusArgument& operator<<(QDBusArgument& out, const Event& value)
{
    out.beginStructure();
    out << value.when << value.year << value.month << value.day << value.hour << value.minute
        << value.timezone << value.attributes << value.flags << value.buttons << value.actions
        << value.recurrences << value.maxSnoozes << value.snoozeLength << value.credentials;
    out.endStructure();
    return out;
}
inline const QDBusArgument& operator>>(const QDBusArgument& in, Event& value)
{
    in.beginStructure();
    in >> value.when >> value.year >> value.month >> value.day >> value.hour >> value.minute
       >> value.timezone >> value.attributes >> value.flags >> value.buttons >> value.actions
       >> value.recurrences >> value.maxSnoozes >> value.snoozeLength >> value.credentials;
    in.endStructure();
    return in;
}
inline void registerTypes()
{
    qDBusRegisterMetaType<Attributes>();
    qDBusRegisterMetaType<Credential>();
    qDBusRegisterMetaType<Button>();
    qDBusRegisterMetaType<Action>();
    qDBusRegisterMetaType<Recurrence>();
    qDBusRegisterMetaType<Event>();
}

inline QString settingsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) +
        QStringLiteral("/closed-sync-v1.ini");
}

inline QString key() { return QStringLiteral("schedule"); }

inline QVariantMap scheduleState()
{
    QSettings settings(settingsPath(), QSettings::IniFormat);
    return settings.value(key()).toMap();
}

inline bool enabled(const QString& profile)
{
    return !profile.isEmpty() &&
        scheduleState().value(QStringLiteral("profile")).toString() == profile;
}

inline QString profile()
{
    return scheduleState().value(QStringLiteral("profile")).toString();
}

inline int interval()
{
    return scheduleState().value(QStringLiteral("interval")).toInt();
}

inline QDBusMessage call(const QString& method, const QVariant& argument)
{
    const auto service = QStringLiteral("com.nokia.time");
    auto request = QDBusMessage::createMethodCall(service, QStringLiteral("/com/nokia/time"),
                                                  service, method);
    request << argument;
    return QDBusConnection::systemBus().call(request, QDBus::Block, 2000);
}

inline void cancel(uint cookie)
{
    if (cookie) call(QStringLiteral("cancel"), QVariant(cookie));
}

inline bool schedule(const QString& profile, int seconds)
{
    if (profile.isEmpty() || seconds <= 0 || seconds > 24 * 60 * 60) return false;
    registerTypes();
    const QByteArray signature = QDBusMetaType::typeToSignature(qMetaTypeId<Event>());
    if (signature != "(iuuuuus(a{ss})ua((a{ss})u)a(u(a{ss})a(sb))a(tuuuuu)iia(sb))") {
        qWarning("STORAGEM_CLOSED_SYNC_EVENT_FORMAT_FAILED");
        return false;
    }
    Event event;
    const auto now = QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() / 1000;
    if (now <= 0 || now > 2147483647 - seconds) return false;
    event.when = int(now) + seconds;
    // Trigger if missed, in user mode, once. No alarm, boot, or keep-alive flag.
    event.flags = (1u << 2) | (1u << 4) | (1u << 12);
    event.attributes.values.insert(QStringLiteral("APPLICATION"), QStringLiteral("StorageM"));
    Action sync;
    // Send the event cookie with a session-bus method call when triggered.
    sync.flags = (1u << 0) | (1u << 4) | (1u << 10);
    sync.attributes.values = {
        {QStringLiteral("DBUS_SERVICE"), QStringLiteral("io.github.newuser124531.StorageM")},
        {QStringLiteral("DBUS_PATH"), QStringLiteral("/links")},
        {QStringLiteral("DBUS_INTERFACE"), QStringLiteral("io.github.newuser124531.StorageM.Links")},
        {QStringLiteral("DBUS_METHOD"), QStringLiteral("ScheduledSync")}
    };
    event.actions.append(sync);
    const QDBusReply<uint> reply = call(QStringLiteral("add_event"), QVariant::fromValue(event));
    if (!reply.isValid() || !reply.value()) {
        qWarning() << "STORAGEM_CLOSED_SYNC_SCHEDULE_FAILED" << reply.error().name();
        return false;
    }
    QSettings settings(settingsPath(), QSettings::IniFormat);
    const auto previous = settings.value(key()).toMap().value(QStringLiteral("cookie")).toUInt();
    settings.setValue(key(), QVariantMap{
        {QStringLiteral("cookie"), reply.value()},
        {QStringLiteral("profile"), profile},
        {QStringLiteral("due"), event.when},
        {QStringLiteral("interval"), seconds}
    });
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        cancel(reply.value());
        qWarning("STORAGEM_CLOSED_SYNC_SETTINGS_FAILED");
        return false;
    }
    cancel(previous);
    qInfo("STORAGEM_CLOSED_SYNC_SCHEDULED");
    return true;
}

inline bool disable()
{
    QSettings settings(settingsPath(), QSettings::IniFormat);
    const auto cookie = settings.value(key()).toMap().value(QStringLiteral("cookie")).toUInt();
    settings.remove(key());
    settings.sync();
    cancel(cookie);
    return settings.status() == QSettings::NoError;
}

inline bool due()
{
    const auto deadline = scheduleState().value(QStringLiteral("due")).toLongLong();
    return deadline > 0 && QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() / 1000 >= deadline - 5;
}

inline bool matches(const QVariantMap& arguments)
{
    const auto received = arguments.value(QStringLiteral("COOKIE")).toUInt();
    return received && due() &&
        received == scheduleState().value(QStringLiteral("cookie")).toUInt();
}
}
