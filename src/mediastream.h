#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QUrl>

class QTcpSocket;

// Serves one explicitly opened cloud file to the phone's media player.
class MediaStream : public QObject {
public:
    ~MediaStream() override;
    bool listen(const QString& name,quint64 size);
    QUrl url() const;
    bool request(quint64& offset,quint64& bytes);
    void deliver(const QByteArray& data);

private:
    void incoming();
    void readHeaders(QTcpSocket* socket);
    void closeWith(QTcpSocket* socket,const QByteArray& status,const QByteArray& extra=QByteArray());

    QTcpServer server_;
    QHash<QTcpSocket*,QByteArray> headers_;
    QPointer<QTcpSocket> reader_,pending_;
    QByteArray path_,mime_;
    quint64 size_=0,position_=0,remaining_=0,requested_=0;
};
