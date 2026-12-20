#include "mediastream.h"
#include "../sdk-probe/live-next/media_wire.h"
#include <QFileInfo>
#include <QHostAddress>
#include <QMimeDatabase>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>

namespace {
constexpr int maxHeader=8192;

QByteArray number(quint64 n){return QByteArray::number(n);}
}

MediaStream::~MediaStream()
{
    server_.close();
    for(auto* socket:server_.findChildren<QTcpSocket*>(QString(),Qt::FindDirectChildrenOnly)){
        socket->disconnect(this);
        socket->abort();
    }
}

bool MediaStream::listen(const QString& name,quint64 size)
{
    size_=size;
    const auto suffix=QFileInfo(name).suffix().toLower().toLatin1();
    path_="/"+QUuid::createUuid().toRfc4122().toHex()+"."+suffix;
    mime_=QMimeDatabase().mimeTypeForFile(name,QMimeDatabase::MatchExtension).name().toLatin1();
    server_.setMaxPendingConnections(4);
    connect(&server_,&QTcpServer::newConnection,this,&MediaStream::incoming);
    return server_.listen(QHostAddress::LocalHost,0);
}

QUrl MediaStream::url()const
{
    return QUrl::fromEncoded("http://127.0.0.1:"+number(server_.serverPort())+path_);
}

void MediaStream::incoming()
{
    while(server_.hasPendingConnections()){
        auto* socket=server_.nextPendingConnection();
        if(headers_.size()>=4){
            socket->abort();
            socket->deleteLater();
            continue;
        }
        headers_.insert(socket,QByteArray());
        socket->setReadBufferSize(maxHeader+1);
        connect(socket,&QTcpSocket::disconnected,this,[this,socket]{
            headers_.remove(socket);
            if(reader_==socket){reader_.clear();remaining_=0;}
            socket->deleteLater();
        });
        connect(socket,&QTcpSocket::readyRead,this,[this,socket]{readHeaders(socket);});
        const QPointer<QTcpSocket> pending(socket);
        QTimer::singleShot(5000,this,[this,pending]{
            if(pending&&headers_.contains(pending.data()))pending->abort();
        });
        readHeaders(socket);
    }
}

void MediaStream::closeWith(QTcpSocket* socket,const QByteArray& status,const QByteArray& extra)
{
    socket->write("HTTP/1.1 "+status+"\r\nConnection: close\r\nContent-Length: 0\r\n"+extra+"\r\n");
    socket->disconnectFromHost();
}

void MediaStream::readHeaders(QTcpSocket* socket)
{
    if(!headers_.contains(socket)){
        socket->abort();
        return;
    }
    auto& header=headers_[socket];
    header+=socket->readAll();
    if(header.size()>maxHeader){socket->abort();return;}
    const auto end=header.indexOf("\r\n\r\n");
    if(end<0)return;
    const auto lines=header.left(end).split('\n');
    const bool body=header.size()!=end+4;
    headers_.remove(socket);
    if(body||lines.isEmpty()){closeWith(socket,"400 Bad Request");return;}
    const auto request=lines.first().trimmed().split(' ');
    if(request.size()!=3||request[1]!=path_||(request[2]!="HTTP/1.1"&&request[2]!="HTTP/1.0")){
        closeWith(socket,"404 Not Found");
        return;
    }
    const bool head=request[0]=="HEAD";
    if(!head&&request[0]!="GET"){closeWith(socket,"405 Method Not Allowed","Allow: GET, HEAD\r\n");return;}

    bool partial=false;
    mf::media::Range range;
    range.end=size_-1;
    for(int i=1;i<lines.size();++i){
        const auto line=lines[i].trimmed();
        const int colon=line.indexOf(':');
        if(colon<1){closeWith(socket,"400 Bad Request");return;}
        const auto key=line.left(colon).trimmed().toLower();
        if(key=="range"){
            if(partial||!mf::media::httpRange(line.mid(colon+1).trimmed().toStdString(),size_,range)){
                closeWith(socket,"416 Range Not Satisfiable","Content-Range: bytes */"+number(size_)+"\r\n");
                return;
            }
            partial=true;
        }
    }
    const auto length=range.end-range.start+1;
    QByteArray response=partial?"HTTP/1.1 206 Partial Content\r\n":"HTTP/1.1 200 OK\r\n";
    response+="Connection: close\r\nCache-Control: no-store\r\nAccept-Ranges: bytes\r\n";
    response+="Content-Type: "+mime_+"\r\nContent-Length: "+number(length)+"\r\n";
    if(partial)response+="Content-Range: bytes "+number(range.start)+"-"+number(range.end)+"/"+number(size_)+"\r\n";
    socket->write(response+"\r\n");
    if(head){socket->disconnectFromHost();return;}
    if(reader_)reader_->abort();
    reader_=socket;
    position_=range.start;
    remaining_=length;
}

bool MediaStream::request(quint64& offset,quint64& bytes)
{
    if(!reader_||!remaining_||requested_||reader_->bytesToWrite()>64*1024)return false;
    pending_=reader_;
    offset=position_;
    requested_=bytes=qMin(remaining_,quint64(mf::media::chunkBytes));
    return true;
}

void MediaStream::deliver(const QByteArray& data)
{
    const auto requested=requested_;
    requested_=0;
    const auto socket=pending_;
    pending_.clear();
    if(!socket||socket!=reader_)return;
    if(quint64(data.size())!=requested||socket->write(data)!=data.size()){
        socket->abort();
        return;
    }
    position_+=requested;
    remaining_-=requested;
    if(!remaining_)socket->disconnectFromHost();
}
