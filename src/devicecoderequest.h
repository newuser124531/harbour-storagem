#pragma once

#include <QDBusContext>
#include <QObject>
#include <QTimer>

// The system collects the code. The app receives only the authentication result.
class DeviceCodeRequest final : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.nemomobile.devicelock.client.Authenticator")
public:
    explicit DeviceCodeRequest(QObject* parent);
    ~DeviceCodeRequest() override;
    void start(const QString& prompt);
    void cancel();

signals:
    void finished(bool verified);
    void diagnostic(const QString& event);

// Qt D-Bus dispatches only public slots. The handlers still validate the sender.
public slots:
    Q_SCRIPTABLE Q_NOREPLY void PermissionGranted(uint method);
    Q_SCRIPTABLE Q_NOREPLY void Aborted();

private:
    bool fromAuthenticator() const;
    void complete(bool verified);
    QString path_;
    QTimer timeout_;
};
