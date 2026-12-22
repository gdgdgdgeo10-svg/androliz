#pragma once
#include <QtNetwork>

// Single-request HTTP connections on IPv4 loopback only. No filesystem
// routing, arbitrary shell commands, remote origins or ADB endpoints.
class WebServer : public QTcpServer {
    QByteArray origin,secret;
    bool remote=false;
    static void send(QTcpSocket *s, QByteArray status, QByteArray type, const QByteArray &body={}, QByteArray extra={}) {
        s->write("HTTP/1.1 "+status+"\r\nConnection: close\r\nCache-Control: no-store\r\n"
            "X-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
            "Cross-Origin-Resource-Policy: same-origin\r\nReferrer-Policy: no-referrer\r\n"
            "Content-Security-Policy: default-src 'self'; img-src 'self' blob:; frame-ancestors 'none'; base-uri 'none'; form-action 'none'\r\n"
            "Content-Type: "+type+"\r\n"+extra+"Content-Length: "+QByteArray::number(body.size())+"\r\n\r\n");
        s->write(body);
        s->disconnectFromHost();
    }
    void handle(QTcpSocket *s) {
        auto fail=[s]{send(s,"403 Forbidden","text/plain","Forbidden");};
        auto raw=s->peek(16384);
        int end=raw.indexOf("\r\n\r\n");
        if(end<0){if(raw.size()>=16384) fail();return;}
        auto lines=raw.left(end).split('\n');
        auto req=lines.takeFirst().trimmed().split(' ');
        if(req.size()!=3 || req[2]!="HTTP/1.1") return fail();
        QMap<QByteArray,QByteArray> headers;
        for(auto line:lines){
            int colon=line.indexOf(':');
            auto key=line.left(colon).trimmed().toLower();
            if(colon<1 || headers.contains(key)) return fail();
            headers.insert(key,line.mid(colon+1).trimmed());
        }
        const auto host=headers.value("host");
        if(headers.contains("transfer-encoding") || host.isEmpty())return fail();
        if(!remote && host!="127.0.0.1:8787" && host!="127.0.0.1:8788")return fail();
        if(req[0]=="GET"){
            static const QMap<QByteArray,QByteArray> types={{"/","text/html; charset=utf-8"},{"/app.js","text/javascript; charset=utf-8"},{"/style.css","text/css"},{"/eclipse.jpg","image/jpeg"}};
            if(!types.contains(req[1])) return send(s,"404 Not Found","text/plain");
            if(req[1]=="/eclipse.jpg")return send(s,"200 OK",types[req[1]],art);
            QFile file(req[1]=="/"?QString(":/web/index.html"):":/web"+QString::fromLatin1(req[1]));
            if(!file.open(QIODevice::ReadOnly))return fail();
            return send(s,"200 OK",types[req[1]],file.readAll());
        }
        if(req[0]!="POST" || req[1]!="/api" || headers.value("origin")!=(remote?origin:"http://"+host) ||
           headers.value("x-androliz")!="1" || headers.value("content-type")!="application/json")return fail();
        if(remote && headers.value("x-androliz-key")!=secret)
            return send(s,"401 Unauthorized","application/json","{}");
        bool ok=false;
        int n=headers.value("content-length").toInt(&ok);
        if(!ok || n<=0 || n>2048 || end+4+n>16384)return fail();
        if(raw.size()<end+4+n)return;
        auto msg=QJsonDocument::fromJson(raw.mid(end+4,n)).object();
        if(msg.isEmpty())return fail();
        QByteArray jpeg;
        const auto info=action(msg,jpeg);
        if(!jpeg.isEmpty())return send(s,"200 OK","image/jpeg",jpeg,
            "X-Frame: "+info["frame"].toString().toLatin1()+"\r\n");
        send(s,"200 OK","application/json",QJsonDocument(info).toJson(QJsonDocument::Compact));
    }
public:
    QByteArray art;
    std::function<QJsonObject(QJsonObject,QByteArray&)> action;
    bool open() {
        connect(this,&QTcpServer::newConnection,this,[this]{
            while(auto s=nextPendingConnection()){
                s->setReadBufferSize(16384);
                connect(s,&QTcpSocket::disconnected,s,&QObject::deleteLater);
                QTimer::singleShot(5000,s,[s]{s->abort();});
                connect(s,&QTcpSocket::readyRead,this,[this,s]{
                    if(s->state()==QAbstractSocket::ConnectedState) handle(s);
                });
            }
        });
        origin=qgetenv("ANDROLIZ_WEB_ORIGIN");
        remote=!origin.isEmpty();
        if(remote){
            const auto url=QUrl::fromEncoded(origin);
            if(!url.isValid() || url.scheme()!="https" || url.host().isEmpty() ||
               !url.path().isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment())return false;
            QFile key(qEnvironmentVariable("ANDROLIZ_WEB_KEY_FILE"));
            if(!key.open(QIODevice::ReadOnly)) return false;
            secret=key.read(256).trimmed();
            if(secret.size()!=64 || QByteArray::fromHex(secret).toHex()!=secret)return false;
        }
        return listen(remote?QHostAddress::AnyIPv4:QHostAddress::LocalHost,8787);
    }
};
