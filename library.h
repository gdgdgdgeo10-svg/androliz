#pragma once
#include <QtWidgets>

namespace Library {
struct Result {
    QString name, serial;
    bool ready=false;
};
inline QString call(QString adb,QStringList args) {
    QProcess p;
    p.start(adb,args);
    if(!p.waitForStarted(2500)||!p.waitForFinished(4500)||p.exitCode()!=0) {
        p.kill();
        p.waitForFinished(500);
        return {};
    }
    return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
}
inline Result detect(QString adb,QString name) {
    Result state{name,{},false};
    for(auto line:call(adb,{"devices"}).split('\n')) {
        auto parts=line.simplified().split(' ');
        if(parts.size()!=2 || parts.last()!="device" ||
           !parts.first().contains(QRegularExpression("^emulator-[0-9]+$"))) continue;
        auto serial=parts.first();
        if(call(adb,{"-s",serial,"emu","avd","name"}).section('\n',0,0).trimmed()!=name) continue;
        state.serial=serial;
        state.ready=call(adb,{"-s",serial,"shell","getprop","sys.boot_completed"})=="1" &&
                    call(adb,{"-s",serial,"shell","am","get-started-user-state","0"})=="RUNNING_UNLOCKED";
        break;
    }
    return state;
}
inline QString label(QString package) {
    static const QMap<QString,QString> names={
        {"chrome","Браузер"},{"settings","Настройки"},{"docs","Диск"},{"maps","Карты"},
        {"documentsui","Файлы"},{"calendar","Календарь"},{"messaging","Сообщения"},
        {"camera2","Камера"},{"photos","Фото"},{"deskclock","Часы"},{"gm","Gmail"},
        {"youtube","YouTube"},{"music","YouTube Music"},{"dialer","Телефон"},
        {"contacts","Контакты"},{"safetyhub","Безопасность"},{"googlequicksearchbox","Поиск"},
        {"stk","SIM-меню"}
    };
    QString key=package.section('.',-1);
    QString custom=QSettings().value("alias/"+package).toString();
    if(!custom.isEmpty()) return custom;
    if(names.contains(key)) return names.value(key);
    if(!key.isEmpty()) key[0]=key[0].toUpper();
    return key.replace('_',' ');
}
inline QPixmap icon(QString key,QString title) {
    QPixmap img(144,144);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2,2);
    auto tone=QColor::fromHsv((int(qChecksum(key.toUtf8()))*37)%360,160,197);
    if(key=="settings") tone=QColor("#596a89");
    if(key=="camera2") tone=QColor("#935ddd");
    if(key=="chrome") tone=QColor("#2078de");
    if(key=="documentsui") tone=QColor("#de862c");
    if(key=="deskclock") tone=QColor("#108d77");
    QLinearGradient bg(0,0,66,72);
    bg.setColorAt(0,tone.lighter(124)); bg.setColorAt(1,tone.darker(110));
    p.setPen(Qt::NoPen); p.setBrush(bg); p.drawRoundedRect(QRectF(2,2,68,68),19,19);
    p.translate(36,36);
    p.setPen(QPen(Qt::white,3,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    if(key=="chrome"){
        p.drawEllipse(QPointF(),18,18);p.drawEllipse(QPointF(),8,18);
        p.drawLine(-17,0,17,0);
    } else if(key=="settings"){
        p.drawEllipse(QPointF(),13,13);p.drawEllipse(QPointF(),4,4);
        for(int i=0;i<8;i++){p.drawLine(0,14,0,18);p.rotate(45);}
    } else if(key=="camera2"){
        p.drawRoundedRect(QRectF(-18,-11,36,26),5,5);
        p.drawEllipse(QPointF(0,2),7,7);p.drawLine(-6,-15,6,-15);
    } else if(key=="documentsui"){
        p.drawPolygon(QPolygonF{{-18,-13},{-5,-13},{0,-8},{18,-8},{18,13},{-18,13}});
        p.drawLine(-18,-4,18,-4);
    } else if(key=="deskclock"){
        p.drawEllipse(QPointF(),17,17);p.drawLine(0,-10,0,0);p.drawLine(0,0,8,4);
    } else if(key=="brand"){
        p.drawRoundedRect(QRectF(-11,-18,22,36),5,5);p.drawLine(-3,12,3,12);
    } else {
        auto font=p.font(); font.setBold(true); font.setPixelSize(27);p.setFont(font);
        p.drawText(QRect(-30,-30,60,60),Qt::AlignCenter,title.left(1).toUpper());
    }
    p.end();
    return img;
}
}
