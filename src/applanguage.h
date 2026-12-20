#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QTranslator>
#include "uipreferences.h"

namespace mf {
inline QString languageCode(const QString& locale)
{
    const auto tag=locale.toLower();
    const auto base=tag.section(QLatin1Char('-'),0,0);
    if(base=="zh"){
        if(tag.endsWith("-hk")||tag.endsWith("-mo"))return QStringLiteral("zh-HK");
        if(tag.contains("-hant")||tag.endsWith("-tw"))return QStringLiteral("zh-Hant");
        return QStringLiteral("zh-Hans");
    }
    if(base=="no")return QStringLiteral("nb");
    if(base=="iw")return QStringLiteral("he");
    if(base=="in")return QStringLiteral("id");
    return base;
}

inline QString installAppLanguage(QCoreApplication& app,QTranslator& translator,UiPreferences& preferences,const QString& path)
{
    const QDir directory(path);
    QFile source(directory.filePath(QStringLiteral("languages.json")));
    QVariantList rows;
    QStringList available{QStringLiteral("en")};
    const auto prefix=QStringLiteral("harbour-drivefish-for-mega_");
    if(source.open(QIODevice::ReadOnly)){
        const auto entries=QJsonDocument::fromJson(source.read(16384)).array();
        for(const auto& entry:entries){
            const auto row=entry.toArray();
            if(row.size()!=2)continue;
            const auto code=row.at(0).toString();
            if(code.isEmpty()||(code!="en"&&!QFileInfo::exists(directory.filePath(prefix+code+QStringLiteral(".qm")))))continue;
            rows.append(QVariantMap{{"code",code},{"name",row.at(1).toString()}});
            if(!available.contains(code))available.append(code);
        }
    }
    auto language=preferences.language();
    if(language.isEmpty()||!available.contains(language)){
        language=QStringLiteral("en");
        for(const auto& locale:QLocale::system().uiLanguages()){
            auto code=languageCode(locale);
            if(code=="zh-HK"&&!available.contains(code))code=QStringLiteral("zh-Hant");
            if(!available.contains(code))continue;
            language=code;
            break;
        }
    }
    if(translator.load(prefix+language+QStringLiteral(".qm"),path))app.installTranslator(&translator);
    preferences.setLanguages(rows,language);
    return language;
}
}
