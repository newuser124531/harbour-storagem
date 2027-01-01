#include <sailfishapp.h>
#include <QCoreApplication>
#include <QTimer>
#include <QLocale>
#include <QTranslator>
#include <cstring>
#include <QGuiApplication>
#include <QQuickView>
#include <QQmlContext>
#include <QQmlError>
#include <QDebug>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QQuickItem>
#include <memory>
#include "liveaccount.h"
#include "linkactivation.h"
#include "uipreferences.h"
#include "applanguage.h"
#include "videopreview.h"
#ifdef STORAGEM_STORE
#include "pdfpreview.h"
#endif
#include <qqml.h>

namespace {
void setAppIdentity(QCoreApplication& app)
{
    app.setOrganizationName(QStringLiteral("io.github.newuser124531"));
    // Use the same Qt identity when the launcher or background worker starts.
    app.setApplicationName(QStringLiteral("StorageM"));
    app.setApplicationVersion(QStringLiteral(QT_STRINGIFY(DRIVEFISH_VERSION)));
}
}

Q_DECL_EXPORT int main(int argc, char **argv)
{
    const bool watch=argc==2&&std::strcmp(argv[1],"--sync-watch")==0;
    if(watch||(argc==2&&std::strcmp(argv[1],"--sync-once")==0)){
        QCoreApplication app(argc,argv);
        setAppIdentity(app);
        UiPreferences preferences;
        QTranslator translator;
        mf::installAppLanguage(app,translator,preferences,QStringLiteral("/usr/share/harbour-storagem/translations"));
        LiveAccount account(preferences, LiveAccount::Mode::BackgroundSync);
        QTimer::singleShot(0,&account,[&account,watch]{account.runUnattended(watch);});
        return app.exec();
    }
    std::unique_ptr<QGuiApplication> app(SailfishApp::application(argc, argv));
    setAppIdentity(*app);
    app->setApplicationDisplayName(QStringLiteral("Newuser Storage M"));

    const auto arguments=app->arguments();
    const bool incoming=arguments.size()==2&&!arguments.last().startsWith(QLatin1Char('-'));
    const bool expectingShare=arguments.contains(QStringLiteral("--share"));
    auto bus=QDBusConnection::sessionBus();
    const auto service=QStringLiteral("io.github.newuser124531.StorageM");
    const auto object=QStringLiteral("/links");
    LinkActivation activation;
    SharedLinkReceiver linkReceiver(activation);
    const auto uri = incoming ? activation.normalize(arguments.last()) : QString();
    const auto serviceRunning=[&]{
        return bus.interface() && bus.interface()->isServiceRegistered(service).value();
    };
    const auto forwardActivation=[&]{
        const auto method=incoming ? QStringLiteral("Open") : QStringLiteral("Activate");
        auto call=QDBusMessage::createMethodCall(service,object,QStringLiteral("io.github.newuser124531.StorageM.Links"),
                                                 method);
        if (incoming) call << uri;
        else call << expectingShare;
        const QDBusReply<bool> reply=bus.call(call,QDBus::Block,3000);
        return reply.isValid()&&reply.value()?0:2;
    };
    if(incoming && uri.isEmpty())return 2;
    if(serviceRunning())return forwardActivation();

    QTranslator translator;
    UiPreferences uiPrefs;
    const auto language=mf::installAppLanguage(*app,translator,uiPrefs,
        SailfishApp::pathTo(QStringLiteral("translations")).toLocalFile());
    const QStringList rtl{QStringLiteral("ar"),QStringLiteral("fa"),QStringLiteral("he"),QStringLiteral("ur")};
    app->setLayoutDirection(rtl.contains(language)?Qt::RightToLeft:Qt::LeftToRight);
    qmlRegisterType<VideoPreview>("DriveFish.Media", 1, 0, "VideoPreview");
#ifdef STORAGEM_STORE
    qmlRegisterType<PdfPreview>("DriveFish.Media", 1, 0, "PdfPreview");
#endif
    LiveAccount liveAccount(uiPrefs, LiveAccount::Mode::Interactive);
    std::unique_ptr<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("liveAccount"), &liveAccount);
    view->rootContext()->setContextProperty(QStringLiteral("linkActivation"), &activation);
    view->rootContext()->setContextProperty(QStringLiteral("uiPrefs"), &uiPrefs);
    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-storagem.qml")));
    if(view->status()!=QQuickView::Ready||!view->rootObject()){
        for(const auto& error:view->errors())qWarning("Newuser Storage M QML startup: %s",qPrintable(error.toString()));
        view->setResizeMode(QQuickView::SizeRootObjectToView);
        view->setSource(SailfishApp::pathTo(QStringLiteral("qml/StartupError.qml")));
        if(view->status()!=QQuickView::Ready||!view->rootObject()){
            qCritical("Newuser Storage M QML startup fallback unavailable.");
            return 2;
        }
    }
    const auto showWindow=[&view]{
        view->show();
        view->requestActivate();
    };
    QObject::connect(&liveAccount,&LiveAccount::protectedContentClosed,&activation,&LinkActivation::clear);
    QObject::connect(&linkReceiver,&SharedLinkReceiver::rejected,&liveAccount,&LiveAccount::rejectSharedLink);
    QObject::connect(&activation,&LinkActivation::activated,view.get(),[&liveAccount,showWindow]{
        liveAccount.noteSharedLink();
        qInfo("DRIVEFISH_LINK_RECEIVED");
        showWindow();
    });
    QObject::connect(&activation,&LinkActivation::activationRequested,view.get(),[&liveAccount,showWindow](bool share){
        if (share) liveAccount.expectSharedItems();
        showWindow();
    });

    // Export the native share and link handlers before accepting D-Bus calls.
    const bool linksReady=bus.registerObject(object,&activation,QDBusConnection::ExportScriptableSlots);
    const bool sharedLinksReady = bus.registerObject(QStringLiteral("/share/importlink"), &linkReceiver,
                                                     QDBusConnection::ExportScriptableSlots);
    const bool sharingReady=view->rootObject()->property("nativeSharingReady").toBool();
    if ((linksReady || sharedLinksReady || sharingReady) && bus.registerService(service)) {
        if (sharingReady) qInfo("DRIVEFISH_SHARE_READY");
        else qWarning("DRIVEFISH_SHARE_PROVIDER_UNAVAILABLE");
        if (linksReady && sharedLinksReady) qInfo("DRIVEFISH_LINK_HANDLERS_READY");
        else qWarning("DRIVEFISH_LINK_HANDLERS_INCOMPLETE");
    } else {
        // Another activation can win the name while this process is loading its UI.
        if(serviceRunning())return forwardActivation();
        qWarning() << "DRIVEFISH_SHARE_REGISTRATION_FAILED" << bus.lastError().name();
    }
    if (expectingShare) liveAccount.expectSharedItems();
    view->show();
    if (incoming) activation.Open(uri);
    return app->exec();
}
