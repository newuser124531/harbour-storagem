// Build-time syntax gate against the target's Qt 5.6 QML parser.
// The private parser is used only by this disposable test executable.
#include <QCoreApplication>
#include <QDirIterator>
#include <QFile>
#include <QDebug>
#include <private/qqmljsengine_p.h>
#include <private/qqmljslexer_p.h>
#include <private/qqmljsparser_p.h>

namespace {
bool parse(const QString& text,const QString& path,bool report){
    QQmlJS::Engine engine;
    QQmlJS::Lexer lexer(&engine);
    lexer.setCode(text,1,true);
    QQmlJS::Parser parser(&engine);
    const bool ok=parser.parse();
    if(!ok&&report){
        for(const auto& diagnostic:parser.diagnosticMessages()){
            qCritical("%s:%d: %s",qPrintable(path),int(diagnostic.loc.startLine),qPrintable(diagnostic.message));
        }
    }
    return ok;
}
}
int main(int argc,char** argv){
    QCoreApplication app(argc,argv);
    if(argc!=2)return 2;
    // Reproduce the precise object-separator bug that caused the 0.8.0 white screen.
    const auto good=QStringLiteral("import QtQuick 2.0\nItem { Item {} Item {} }\n");
    const auto bad=QStringLiteral("import QtQuick 2.0\nItem { Item {}; Item {} }\n");
    if(!parse(good,QStringLiteral("valid fixture"),true)||parse(bad,QStringLiteral("invalid fixture"),false)){
        qCritical("QML syntax gate self-test failed.");
        return 2;
    }
    const QString root=QString::fromLocal8Bit(argv[1]);
    QDirIterator files(root,QStringList()<<QStringLiteral("*.qml"),QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
    int count=0;
    bool ok=true;
    while(files.hasNext()){
        const auto path=files.next();
        QFile source(path);
        if(!source.open(QIODevice::ReadOnly)){qCritical("Cannot read %s",qPrintable(path));return 2;}
        ++count;
        if(!parse(QString::fromUtf8(source.readAll()),path,true))ok=false;
    }
    if(!ok||!count)return 1;
    qInfo("MEGAFISH QML SYNTAX PASS: %d files (Qt %s)",count,qVersion());
    return 0;
}
