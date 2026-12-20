#pragma once
#include <QObject>
#include <QSettings>
#include <QStandardPaths>
#include <QVariantList>
class UiPreferences final : public QObject {
    Q_OBJECT
    Q_PROPERTY(int appearance READ appearance WRITE setAppearance NOTIFY changed)
    Q_PROPERTY(int density READ density WRITE setDensity NOTIFY changed)
    Q_PROPERTY(int textSize READ textSize WRITE setTextSize NOTIFY changed)
    Q_PROPERTY(int iconSize READ iconSize WRITE setIconSize NOTIFY changed)
    Q_PROPERTY(int defaultIconSize READ defaultIconSize CONSTANT)
    Q_PROPERTY(bool outlineIcons READ outlineIcons WRITE setOutlineIcons NOTIFY changed)
    Q_PROPERTY(QString downloadFolder READ downloadFolder NOTIFY changed)
    Q_PROPERTY(QString syncFolder READ syncFolder NOTIFY changed)
    Q_PROPERTY(bool automaticSync READ automaticSync WRITE setAutomaticSync NOTIFY changed)
    Q_PROPERTY(bool syncWifiOnly READ syncWifiOnly WRITE setSyncWifiOnly NOTIFY changed)
    Q_PROPERTY(bool backgroundSync READ backgroundSync WRITE setBackgroundSync NOTIFY changed)
    Q_PROPERTY(int downloadLimitKiB READ downloadLimitKiB NOTIFY changed)
    Q_PROPERTY(int uploadLimitKiB READ uploadLimitKiB NOTIFY changed)
    Q_PROPERTY(bool wifiTransfers READ wifiTransfers WRITE setWifiTransfers NOTIFY changed)
    Q_PROPERTY(bool skipFailedTransfers READ skipFailedTransfers WRITE setSkipFailedTransfers NOTIFY changed)
    Q_PROPERTY(bool parallelTransfers READ parallelTransfers WRITE setParallelTransfers NOTIFY changed)
    Q_PROPERTY(bool resumeQueuedDownloads READ resumeQueuedDownloads WRITE setResumeQueuedDownloads NOTIFY changed)
    Q_PROPERTY(bool resumeQueuedUploads READ resumeQueuedUploads WRITE setResumeQueuedUploads NOTIFY changed)
    Q_PROPERTY(bool grid READ grid WRITE setGrid NOTIFY changed)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    Q_PROPERTY(QString activeLanguage READ activeLanguage CONSTANT)
    Q_PROPERTY(QVariantList languages READ languages CONSTANT)
public:
    explicit UiPreferences(QObject* parent=nullptr):QObject(parent),settings_(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)+QStringLiteral("/appearance-v1.ini"),QSettings::IniFormat){settings_.setFallbacksEnabled(false);}
    // An existing Plain preference is preserved. The former Fjord setting follows Sailfish.
    int appearance()const{return settings_.value(QStringLiteral("appearance"),1).toInt()==0?0:1;}
    int density()const{return qBound(0,settings_.value(QStringLiteral("density"),1).toInt(),2);}
    int textSize()const{
        const int previous = settings_.value(QStringLiteral("largeText"),false).toBool()?2:1;
        return qBound(0,settings_.value(QStringLiteral("textSize"),previous).toInt(),2);
    }
    int defaultIconSize() const { return 2; }
    int iconSize()const{return qBound(0,settings_.value(QStringLiteral("iconSize"),defaultIconSize()).toInt(),2);}
    bool outlineIcons()const{return settings_.value(QStringLiteral("outlineIcons"),false).toBool();}
    QString language()const{return settings_.value(QStringLiteral("language")).toString();}
    void setLanguage(const QString& code){
        if(code==language())return;
        bool available=code.isEmpty();
        for(const auto& row:languages_)if(row.toMap().value("code").toString()==code)available=true;
        if(!available)return;
        settings_.setValue(QStringLiteral("language"),code);
        settings_.sync();
        emit changed();
    }
    QString activeLanguage()const{return activeLanguage_;}
    QVariantList languages()const{return languages_;}
    void setLanguages(const QVariantList& rows, const QString& active){languages_=rows;activeLanguage_=active;}
    bool automaticSync()const{return settings_.value(QStringLiteral("automaticSync"),false).toBool();}
    void setAutomaticSync(bool v){if(v!=automaticSync()){settings_.setValue(QStringLiteral("automaticSync"),v);settings_.sync();emit changed();}}
    bool syncWifiOnly()const{return settings_.value(QStringLiteral("syncWifiOnly"),false).toBool();}
    void setSyncWifiOnly(bool value){
        if(value==syncWifiOnly())return;
        settings_.setValue(QStringLiteral("syncWifiOnly"),value);
        settings_.sync();
        emit changed();
    }
    bool backgroundSync()const{return settings_.value(QStringLiteral("backgroundSync"),false).toBool();}
    void setBackgroundSync(bool value){
        if(value==backgroundSync())return;
        settings_.setValue(QStringLiteral("backgroundSync"),value);
        settings_.sync();
        emit changed();
    }
    QString downloadFolder() const { return settings_.value(QStringLiteral("downloadFolder")).toString(); }
    QString syncFolder() const { return settings_.value(QStringLiteral("syncFolder")).toString(); }
    void setStorageFolder(bool sync, const QString& folder) {
        const auto key = sync ? QStringLiteral("syncFolder") : QStringLiteral("downloadFolder");
        if (folder.isEmpty()) settings_.remove(key);
        else settings_.setValue(key, folder);
        settings_.sync();
        emit changed();
    }
    bool grid()const{return settings_.value(QStringLiteral("grid"),false).toBool();}
    QByteArray appPasscodeVerifier() const {
        return settings_.value(QStringLiteral("appPasscodeVerifier")).toByteArray();
    }
    bool saveAppPasscodeVerifier(const QByteArray& value) {
        const auto previous=appPasscodeVerifier();
        const auto key=QStringLiteral("appPasscodeVerifier");
        settings_.setValue(key,value);
        settings_.sync();
        if(settings_.status()==QSettings::NoError)return true;
        settings_.setValue(key,previous);
        settings_.sync();
        return false;
    }
    QVariant folderView(const QString& key, const QString& field, const QVariant& fallback) const {
        return key.isEmpty() ? fallback : settings_.value(QStringLiteral("folders/")+key+QLatin1Char('/')+field,fallback);
    }
    void setFolderView(const QString& key, const QString& field, const QVariant& value) {
        if (key.isEmpty()) return;
        settings_.setValue(QStringLiteral("folders/")+key+QLatin1Char('/')+field,value);
        settings_.sync();
        emit changed();
    }
    int downloadLimitKiB()const{return qBound(0,settings_.value(QStringLiteral("downloadLimitKiB"),0).toInt(),65536);}
    int uploadLimitKiB()const{return qBound(0,settings_.value(QStringLiteral("uploadLimitKiB"),0).toInt(),65536);}
    Q_INVOKABLE void setBandwidth(int download,int upload){
        if(download<0||download>65536||upload<0||upload>65536||
           (download==downloadLimitKiB()&&upload==uploadLimitKiB()))return;
        settings_.setValue(QStringLiteral("downloadLimitKiB"),download);
        settings_.setValue(QStringLiteral("uploadLimitKiB"),upload);
        settings_.sync();
        emit changed();
    }
    bool wifiTransfers()const{return settings_.value(QStringLiteral("wifiTransfers"),false).toBool();}
    bool skipFailedTransfers()const{return settings_.value(QStringLiteral("skipFailedTransfers"),false).toBool();}
    bool parallelTransfers()const{return settings_.value(QStringLiteral("parallelTransfers"),false).toBool();}
    bool resumeQueuedDownloads()const{return settings_.value(QStringLiteral("resumeQueuedDownloads"),false).toBool();}
    bool resumeQueuedUploads()const{return settings_.value(QStringLiteral("resumeQueuedUploads"),false).toBool();}
    void setWifiTransfers(bool value){
        if(value==wifiTransfers())return;
        settings_.setValue(QStringLiteral("wifiTransfers"),value);settings_.sync();emit changed();
    }
    void setSkipFailedTransfers(bool value){
        if(value==skipFailedTransfers())return;
        settings_.setValue(QStringLiteral("skipFailedTransfers"),value);settings_.sync();emit changed();
    }
    void setParallelTransfers(bool value){
        if(value==parallelTransfers())return;
        settings_.setValue(QStringLiteral("parallelTransfers"),value);settings_.sync();emit changed();
    }
    void setResumeQueuedDownloads(bool value){
        if(value==resumeQueuedDownloads())return;
        settings_.setValue(QStringLiteral("resumeQueuedDownloads"),value);settings_.sync();emit changed();
    }
    void setResumeQueuedUploads(bool value){
        if(value==resumeQueuedUploads())return;
        settings_.setValue(QStringLiteral("resumeQueuedUploads"),value);settings_.sync();emit changed();
    }
    void setAppearance(int v){if(v>=0&&v<=1&&v!=appearance()){settings_.setValue(QStringLiteral("appearance"),v);settings_.sync();emit changed();}}
    void setDensity(int v){if(v>=0&&v<=2&&v!=density()){settings_.setValue(QStringLiteral("density"),v);settings_.sync();emit changed();}}
    void setGrid(bool v){if(v!=grid()){settings_.setValue(QStringLiteral("grid"),v);settings_.sync();emit changed();}}
    void setTextSize(int size){
        if(size<0||size>2||size==textSize())return;
        settings_.setValue(QStringLiteral("textSize"),size);
        settings_.sync();
        emit changed();
    }
    void setIconSize(int size){
        if(size<0||size>2||size==iconSize())return;
        settings_.setValue(QStringLiteral("iconSize"),size);
        settings_.sync();
        emit changed();
    }
    void setOutlineIcons(bool enabled){
        if(enabled==outlineIcons())return;
        settings_.setValue(QStringLiteral("outlineIcons"),enabled);
        settings_.sync();
        emit changed();
    }
    Q_INVOKABLE void resetAppearanceSizing(){
        if(textSize()==1&&density()==1&&iconSize()==defaultIconSize())return;
        settings_.setValue(QStringLiteral("textSize"),1);
        settings_.setValue(QStringLiteral("density"),1);
        settings_.remove(QStringLiteral("iconSize"));
        settings_.sync();
        emit changed();
    }
signals:
    void changed();
private:
    QSettings settings_;
    QVariantList languages_;
    QString activeLanguage_;
};
