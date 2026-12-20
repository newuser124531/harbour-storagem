#include <sailfishapp.h>
#include <QCoreApplication>
#include <QTimer>
#include <QLocale>
#include <QTranslator>
#include <cstring>
#include <QGuiApplication>
#include <QQuickView>
#include <QQmlContext>
#include <QQmlComponent>
#include <QQmlError>
#include <QDirIterator>
#include <QFileInfo>
#include <QDebug>
#include <QDBusConnection>
#include <QDBusError>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QQuickItem>
#include <memory>
#include "diagnostics.h"
#include "accountpreview.h"
#include "liveaccount.h"
#include "linkactivation.h"
#include "uipreferences.h"
#include "applanguage.h"
#include "videopreview.h"
#include <qqml.h>

int main(int argc, char **argv)
{
    const bool watch=argc==2&&std::strcmp(argv[1],"--sync-watch")==0;
    if(watch||(argc==2&&std::strcmp(argv[1],"--sync-once")==0)){
        QCoreApplication app(argc,argv);
        app.setOrganizationName(QStringLiteral("org.megafish"));
        app.setApplicationName(QStringLiteral("MegaFish"));
        app.setApplicationVersion(QStringLiteral("0.38.0"));
        UiPreferences preferences;
        QTranslator translator;
        mf::installAppLanguage(app,translator,preferences,QStringLiteral("/usr/share/harbour-megafish/translations"));
        LiveAccount account(preferences);
        QTimer::singleShot(0,&account,[&account,watch]{account.runUnattended(watch);});
        return app.exec();
    }
    std::unique_ptr<QGuiApplication> app(SailfishApp::application(argc, argv));
    app->setOrganizationName(QStringLiteral("org.megafish"));
    app->setApplicationName(QStringLiteral("MegaFish"));
    app->setApplicationDisplayName(QStringLiteral("DriveFish for MEGA"));
    app->setApplicationVersion(QStringLiteral("0.38.0"));
    QTranslator translator;
    UiPreferences uiPrefs;
    const auto language=mf::installAppLanguage(*app,translator,uiPrefs,
        SailfishApp::pathTo(QStringLiteral("translations")).toLocalFile());
    const QStringList rtl{QStringLiteral("ar"),QStringLiteral("fa"),QStringLiteral("he"),QStringLiteral("ur")};
    app->setLayoutDirection(rtl.contains(language)?Qt::RightToLeft:Qt::LeftToRight);
    const auto arguments=app->arguments();
    const bool incoming=arguments.size()==2&&!arguments.last().startsWith(QLatin1Char('-'));
    auto bus=QDBusConnection::sessionBus();
    const auto service=QStringLiteral("org.megafish.MegaFish");
    const auto object=QStringLiteral("/links");
    LinkActivation activation;
    SharedLinkReceiver linkReceiver(activation);
    const auto uri = incoming ? activation.normalize(arguments.last()) : QString();
    if(incoming){
        if(uri.isEmpty())return 2;
        if(bus.interface()&&bus.interface()->isServiceRegistered(service).value()){
            auto call=QDBusMessage::createMethodCall(service,object,QStringLiteral("org.megafish.MegaFish.Links"),
                                                      QStringLiteral("Open"));
            call<<uri;
            const QDBusReply<bool> reply=bus.call(call,QDBus::Block,3000);
            return reply.isValid()&&reply.value()?0:2;
        }
    }
    qmlRegisterType<VideoPreview>("MegaFish.Media", 1, 0, "VideoPreview");
    Diagnostics diagnostics;
    AccountPreview accountPreview;
    LiveAccount liveAccount(accountPreview,uiPrefs);
    std::unique_ptr<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("diagnostics"), &diagnostics);
    view->rootContext()->setContextProperty(QStringLiteral("accountPreview"), &accountPreview);
    view->rootContext()->setContextProperty(QStringLiteral("liveAccount"), &liveAccount);
    view->rootContext()->setContextProperty(QStringLiteral("linkActivation"), &activation);
    view->rootContext()->setContextProperty(QStringLiteral("uiPrefs"), &uiPrefs);
    // Optional device-side import/type resolution check. It creates no
    // account worker and does not instantiate the individual pages.
    if(app->arguments().contains(QStringLiteral("--check-qml"))){
        const auto root=SailfishApp::pathTo(QStringLiteral("qml")).toLocalFile();
        QDirIterator it(root,QStringList()<<QStringLiteral("*.qml"),QDir::Files,QDirIterator::Subdirectories);
        int count=0;bool ok=true;
        while(it.hasNext()){
            const auto path=it.next();
            QQmlComponent component(view->engine(),QUrl::fromLocalFile(path));
            ++count;
            if(!component.isReady()){
                const auto filename=QFileInfo(path).fileName();
                const auto module=filename=="PdfViewport.qml"?QStringLiteral("Sailfish.Office.PDF"):
                    filename=="SystemFilePicker.qml"?QStringLiteral("Sailfish.Pickers"):QString();
                const auto errors=component.errors();
                const auto missing=QStringLiteral("module \"%1\"").arg(module);
                bool optionalMissing=!module.isEmpty()&&!errors.isEmpty();
                for(const auto& error:errors)optionalMissing=optionalMissing&&error.description().startsWith(missing)&&
                    error.description().endsWith(QStringLiteral(" is not installed"));
                if(optionalMissing){qInfo("Optional MegaFish viewer module unavailable: %s",qPrintable(module));continue;}
                ok=false;
                for(const auto& error:errors)qWarning("MegaFish QML check: %s",qPrintable(error.toString()));
            }
        }
        if(!ok||!count)return 2;
        qInfo("MegaFish QML component check PASS (%d files)",count);
        return 0;
    }
    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-megafish.qml")));
    if(view->status()!=QQuickView::Ready||!view->rootObject()){
        for(const auto& error:view->errors())qWarning("MegaFish QML startup: %s",qPrintable(error.toString()));
        view->setResizeMode(QQuickView::SizeRootObjectToView);
        view->setSource(SailfishApp::pathTo(QStringLiteral("qml/StartupError.qml")));
        if(view->status()!=QQuickView::Ready||!view->rootObject()){
            qCritical("MegaFish QML startup fallback unavailable.");
            return 2;
        }
    }
    // Export the session entry points before claiming the app's D-Bus name.
    const bool linksReady=bus.registerObject(object,&activation,QDBusConnection::ExportScriptableSlots);
    const bool sharedLinksReady = bus.registerObject(QStringLiteral("/share/importlink"), &linkReceiver,
                                                     QDBusConnection::ExportScriptableSlots);
    const bool sharingReady=view->rootObject()->property("nativeSharingReady").toBool();
    if ((linksReady || sharedLinksReady || sharingReady) && bus.registerService(service)) {
        if (sharingReady) qInfo("MEGAFISH_SHARE_READY");
        else qWarning("MEGAFISH_SHARE_PROVIDER_UNAVAILABLE");
        if (linksReady && sharedLinksReady) qInfo("MEGAFISH_LINK_HANDLERS_READY");
        else qWarning("MEGAFISH_LINK_HANDLERS_INCOMPLETE");
    } else {
        qWarning() << "MEGAFISH_SHARE_REGISTRATION_FAILED" << bus.lastError().name();
    }
    QObject::connect(&liveAccount,&LiveAccount::protectedContentClosed,&activation,&LinkActivation::clear);
    QObject::connect(&linkReceiver,&SharedLinkReceiver::rejected,&liveAccount,&LiveAccount::rejectSharedLink);
    QObject::connect(&activation,&LinkActivation::activated,view.get(),[&view,&liveAccount]{
        liveAccount.noteSharedLink();
        qInfo("MEGAFISH_LINK_RECEIVED");
        view->show();
        view->requestActivate();
    });
    if (app->arguments().contains(QStringLiteral("--share"))) liveAccount.expectSharedItems();
    view->show();
    if (incoming) activation.Open(uri);
    return app->exec();
}
