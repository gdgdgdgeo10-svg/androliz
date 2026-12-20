#pragma once
#include <QtWidgets>
#include <QtNetwork>

// Wire subset of Android SDK emulator/lib/emulator_controller.proto.
// Each uncompressed gRPC message has a five-byte network-order prefix.
namespace Controller {
inline QByteArray var(quint64 n) {
    QByteArray v;
    while(n>=128){ v.append(char((n&127)|128)); n>>=7; }
    v.append(char(n)); return v;
}
inline QByteArray integer(int k,quint64 n) {return var(k*8)+var(n);}
inline QByteArray bytes(int k,const QByteArray &v) {return var(k*8+2)+var(v.size())+v;}
inline quint64 take(QByteArrayView &s) {
    quint64 v=0;
    for(int shift=0;shift<64 && !s.isEmpty();shift+=7) {
        auto b=quint8(s[0]); s=s.sliced(1);
        v|=quint64(b&127)<<shift;
        if(!(b&128)) return v;
    }
    s={};return 0;
}
struct Field {int k=0;quint64 n=0;QByteArrayView data;};
inline Field next(QByteArrayView &s) {
    auto t=take(s);Field f; f.k=int(t>>3);
    int wire=t&7;
    if(wire==0){f.n=take(s);return f;}
    auto size=wire==2?take(s):wire==1?8ULL:wire==5?4ULL:~0ULL;
    if(size>quint64(s.size())) {s={};return {};}
    f.data=s.first(qsizetype(size)); s=s.sliced(qsizetype(size)); return f;
}
inline QImage image(QByteArrayView data,int &rotation) {
    int w=0,h=0,mode=0,angle=0;
    QByteArrayView pixels;
    while(!data.isEmpty()) {
        auto field=next(data);
        if(field.k==4) pixels=field.data;
        if(field.k!=1) continue;
        while(!field.data.isEmpty()){
            auto fmt=next(field.data);
            if(fmt.k==1)mode=int(fmt.n);
            if(fmt.k==3)w=int(fmt.n);
            if(fmt.k==4)h=int(fmt.n);
            if(fmt.k==2)while(!fmt.data.isEmpty()){
                auto r=next(fmt.data);
                if(r.k==1) angle=int(r.n);
            }
        }
    }
    if(w<=0||h<=0||w>8192||h>8192||mode!=1||pixels.size()!=w*h*4)return {};
    rotation=angle;
    return QImage(reinterpret_cast<const uchar*>(pixels.data()),w,h,w*4,QImage::Format_RGBX8888).copy();
}
}

class AndroidScreen : public QWidget {
    QNetworkAccessManager net;
    QPointer<QNetworkReply> video;
    QByteArray token,buf;
    QString current;
    int port=0,angle=0;
    QImage frame;
    QTimer retry;
    bool down=false;
    QPoint last;
    QElapsedTimer motion;
    QRect viewport() const {
        auto size=frame.isNull()?QSize(480,854):frame.size();
        size.scale(qMax(1,width()-24),qMax(1,height()-24),Qt::KeepAspectRatio);
        return QRect(QPoint((width()-size.width())/2,(height()-size.height())/2),size);
    }
    QNetworkReply* request(QString method,const QByteArray &msg) {
        QNetworkRequest req(QUrl(QString("http://127.0.0.1:%1/android.emulation.control.EmulatorController/").arg(port)+method));
        req.setAttribute(QNetworkRequest::Http2DirectAttribute,true);
        req.setAttribute(QNetworkRequest::CacheSaveControlAttribute,false);
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setRawHeader("Content-Type","application/grpc");
        req.setRawHeader("te","trailers");
        req.setRawHeader("authorization","Bearer "+token);
        QByteArray payload(5,0);
        qToBigEndian<quint32>(quint32(msg.size()),payload.data()+1);
        auto reply=net.post(req,payload+msg);
        connect(reply,&QNetworkReply::finished,reply,&QObject::deleteLater);
        return reply;
    }
    void discover() {
        if(current.isEmpty()||video) return;
        QStringList roots={qEnvironmentVariable("XDG_RUNTIME_DIR"),QDir::tempPath(),
                           QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation),
                           QDir::homePath()+"/.android",qEnvironmentVariable("ANDROID_USER_HOME")};
#ifdef Q_OS_WIN
        roots<<qEnvironmentVariable("LOCALAPPDATA")+"/Temp";
#endif
        for(const auto &root:roots) {
            if(root.isEmpty()) continue;
            QDir dir(root+"/avd/running");
            for(const auto &fi:dir.entryInfoList({"pid_*.ini"},QDir::Files|QDir::NoSymLinks,QDir::Time)){
                QFile file(fi.absoluteFilePath());
                if(!file.open(QIODevice::ReadOnly))continue;
                QMap<QByteArray,QByteArray> info;
                for(auto line:file.read(65536).split('\n')){
                    auto i=line.indexOf('=');
                    if(i>0)info[line.left(i).trimmed()]=line.mid(i+1).trimmed();
                }
                if(QString::fromUtf8(info["avd.name"])!=current) continue;
                port=info["grpc.port"].toInt();token=info["grpc.token"];
                if(port<1||port>65535||token.isEmpty()||token.contains('\r'))continue;
                stream();return;
            }
        }
    }
    void stream() {
        buf.clear();
        video=request("streamScreenshot",Controller::integer(1,1));
        connect(video,&QNetworkReply::readyRead,this,[this]{
            if(!video) return;
            buf+=video->readAll();
            qsizetype i=0;
            QByteArrayView newest;
            while(buf.size()-i>=5){
                auto n=qFromBigEndian<quint32>(buf.constData()+i+1);
                if(buf.at(i)!=0||n>64*1024*1024){video->abort();return;}
                if(buf.size()-i-5<n)break;
                newest=QByteArrayView(buf).sliced(i+5,n); i+=5+n;
            }
            if(!newest.isEmpty()){
                auto img=Controller::image(newest,angle);
                if(!img.isNull()){frame=std::move(img);update();}
            }
            if(i)buf.remove(0,i);
        });
        connect(video,&QNetworkReply::finished,this,[this]{
            video=nullptr;
            down=false; frame={};update();
        });
    }
    void touch(QPoint pos,int pressure) {
        if(frame.isNull()||!video)return;
        auto r=viewport();
        int w=frame.width(),h=frame.height();
        int x=qBound(0,(pos.x()-r.x())*w/r.width(),w-1);
        int y=qBound(0,(pos.y()-r.y())*h/r.height(),h-1);
        int u=x,v=y;
        if(angle==1){u=h-1-y;v=x;}
        if(angle==2){u=w-1-x;v=h-1-y;}
        if(angle==3){u=y;v=w-1-x;}
        using namespace Controller;
        request("sendTouch",bytes(1,integer(1,u)+integer(2,v)+integer(3,0)+integer(4,pressure)));
        last=pos;
    }
    void mousePressEvent(QMouseEvent *e) override {
        if(!viewport().contains(e->position().toPoint())) return;
        if(current.isEmpty()){if(wake)wake();return;}
        if(e->button()==Qt::RightButton){key("GoBack");return;}
        if(e->button()!=Qt::LeftButton||frame.isNull())return;
        down=true;motion.start();touch(e->position().toPoint(),600);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if(down && motion.elapsed()>=12){motion.restart();touch(e->position().toPoint(),600);}
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if(down){touch(e->position().toPoint(),0);down=false;}
    }
    void focusOutEvent(QFocusEvent *e) override {
        if(down){touch(last,0);down=false;} QWidget::focusOutEvent(e);
    }
    void keyPressEvent(QKeyEvent *e) override {
        static const QMap<int,QByteArray> map={{Qt::Key_Backspace,"Backspace"},{Qt::Key_Return,"Enter"},
            {Qt::Key_Enter,"Enter"},{Qt::Key_Escape,"GoBack"},{Qt::Key_Up,"ArrowUp"},
            {Qt::Key_Down,"ArrowDown"},{Qt::Key_Left,"ArrowLeft"},{Qt::Key_Right,"ArrowRight"},
            {Qt::Key_Delete,"Delete"}};
        if(map.contains(e->key()))key(map.value(e->key()));
        else if(!e->text().isEmpty() && !(e->modifiers()&(Qt::ControlModifier|Qt::AltModifier)))key(e->text().toUtf8());
        else QWidget::keyPressEvent(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        QRect r=viewport();
        for(int i=10;i>0;--i){
            p.setPen(Qt::NoPen);p.setBrush(QColor(0,0,0,8));
            p.drawRoundedRect(r.adjusted(-i,-i,i,i),i+8,i+8);
        }
        p.setPen(QPen(QColor("#484848"),1));p.setBrush(QColor("#090909"));
        p.drawRoundedRect(r.adjusted(-5,-5,5,5),14,14);
        if(!frame.isNull()) { p.drawImage(r,frame);return; }
        p.translate(r.topLeft());p.scale(r.width()/480.,r.height()/854.);
        QPainterPath clip;clip.addRoundedRect(QRectF(0,0,480,854),14,14);p.setClipPath(clip);
        p.fillRect(QRect(0,0,480,854),Qt::black);
        // Backlit horizon and a monochrome corona around the unlit disc.
        QRadialGradient halo(240,409,287);
        halo.setColorAt(0,Qt::black);halo.setColorAt(.46,QColor("#cccccc"));
        halo.setColorAt(.49,QColor("#505050"));halo.setColorAt(.57,QColor("#282828"));
        halo.setColorAt(.76,QColor("#0c0c0c"));halo.setColorAt(1,Qt::black);
        p.fillRect(QRect(0,100,480,600),halo);
        QRandomGenerator stars(1427);
        p.setPen(Qt::NoPen);
        for(int i=0;i<330;++i){
            const int x=stars.bounded(480),y=stars.bounded(630);
            p.setBrush(QColor(255,255,255,stars.bounded(40,190)));
            double radius=stars.bounded(10)==0?1.3:0.65;
            p.drawEllipse(QPointF(x,y),radius,radius);
        }
        QConicalGradient ring(240,409,125);
        ring.setColorAt(0,Qt::white);ring.setColorAt(.28,QColor("#909090"));
        ring.setColorAt(.56,QColor("#252525"));ring.setColorAt(.80,QColor("#929292"));ring.setColorAt(1,Qt::white);
        p.setBrush(Qt::black);p.setPen(QPen(QBrush(ring),2.6));p.drawEllipse(QPointF(240,409),134,134);
        QRadialGradient light(163,299,98);
        light.setColorAt(0,Qt::white);light.setColorAt(.07,QColor(255,255,255,190));
        light.setColorAt(.25,QColor(255,255,255,50));light.setColorAt(1,QColor(255,255,255,0));
        p.setPen(Qt::NoPen);p.setBrush(light);p.drawEllipse(QPointF(163,299),98,98);
        for(int i=0;i<43;i++){
            QPainterPath wave;
            wave.moveTo(-2,505+5.0*i);
            wave.cubicTo(136,457+6.6*i,228,697-1.6*i,486,509+4.0*i);
            p.setPen(QPen(QColor(255,255,255,qMax(8,105-i*3)),1.0));p.setBrush(Qt::NoBrush);
            p.drawPath(wave);
        }
        auto font=p.font();font.setPixelSize(83);font.setWeight(QFont::Light);
        font.setLetterSpacing(QFont::AbsoluteSpacing,-3);
        p.setFont(font);p.setPen(Qt::white);
        p.drawText(QRect(0,68,480,106),Qt::AlignCenter,QTime::currentTime().toString("HH:mm"));
        font.setLetterSpacing(QFont::AbsoluteSpacing,0);
        font.setPixelSize(20);font.setWeight(QFont::Normal);p.setFont(font);p.setPen(QColor("#bcbcbc"));
        p.drawText(QRect(0,167,480,38),Qt::AlignCenter,QLocale(QLocale::Russian).toString(QDate::currentDate(),"dddd, d MMMM"));
        p.setBrush(QColor("#101010"));p.setPen(QPen(QColor("#595959"),1.6));
        p.drawEllipse(QPointF(240,701),36,36);
        p.setPen(QPen(Qt::white,3.8,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(QRectF(225,686,30,30),125*16,290*16);
        if(current.isEmpty())p.drawLine(240,682,240,700);
        font.setPixelSize(19);font.setWeight(QFont::Medium);p.setFont(font);
        p.drawText(QRect(0,745,480,42),Qt::AlignCenter,current.isEmpty()?"Запустить Android":"Подключение к Android…");
        p.setPen(Qt::NoPen);p.setBrush(QColor("#bcbcbc"));p.drawRoundedRect(QRectF(178,830,124,5),3,3);
    }
public:
    std::function<void()> wake;
    AndroidScreen() {
        net.setProxy(QNetworkProxy::NoProxy);
        setMinimumSize(142,180);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        connect(&retry,&QTimer::timeout,this,[this]{if(!current.isEmpty()) discover(); else update();});
        retry.start(1600);
    }
    ~AndroidScreen() override {attach({});}
    void attach(QString name) {
        if(current==name)return;
        if(video){video->disconnect(this);video->abort();video=nullptr;}
        down=false;frame={};buf.clear();current=name;
        if(!name.isEmpty())discover();
        update();
    }
    bool live() const { return !frame.isNull(); }
    void key(const QByteArray &name) {
        if(video && live())request("sendKey",Controller::integer(2,2)+Controller::bytes(4,name));
    }
    bool saveFrame(QString path) const {return live() && frame.save(path,"PNG");}
};
