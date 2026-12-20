#pragma once
#include <QtWidgets>

namespace Style {
inline QIcon icon(QString name, QColor color=QColor("#d5d5d5")) {
    QPixmap img(96,96);img.fill(Qt::transparent);
    QPainter p(&img);p.setRenderHint(QPainter::Antialiasing);p.scale(4,4);
    p.setPen(QPen(color,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if(name=="brand"){
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#f8f8f8"));p.drawRoundedRect(QRectF(0,0,24,24),7,7);
        p.setBrush(QColor("#030303"));p.drawEllipse(QPointF(11,13),6,6);
        p.drawRoundedRect(QRectF(15,5,4,14),2,2);
        p.setBrush(QColor("#f8f8f8"));p.drawEllipse(QPointF(11,13),2.6,2.6);
    }else if(name=="market"){
        p.setPen(Qt::NoPen);p.setBrush(QColor("#ffffff"));p.drawPolygon(QPolygonF{{3,1},{14,12},{3,23}});
        p.setBrush(QColor("#bcbcbc"));p.drawPolygon(QPolygonF{{3,1},{17,9},{14,12}});
        p.setBrush(QColor("#909090"));p.drawPolygon(QPolygonF{{3,23},{14,12},{17,15}});
        p.setBrush(QColor("#dedede"));p.drawPolygon(QPolygonF{{14,12},{17,9},{22,12},{17,15}});
    }else if(name=="settings"){
        for(int i:{6,12,18}) {
            int x=i==12?15:9;
            p.drawLine(4,i,x-2,i);p.drawLine(x+2,i,20,i);p.drawEllipse(QPoint(x,i),2,2);
        }
    }else if(name=="search"){
        p.drawEllipse(QPoint(10,10),6,6);p.drawLine(15,15,20,20);
    }else if(name=="refresh"){
        p.drawArc(QRectF(4,4,16,16),42*16,273*16);p.drawPolyline(QPolygonF{{19,3},{19,8},{14,8}});
    }else if(name=="apk"){
        p.drawLine(12,3,12,15);p.drawPolyline(QPolygonF{{7,10},{12,15},{17,10}});
        p.drawPolyline(QPolygonF{{4,15},{4,20},{20,20},{20,15}});
    }else if(name=="start"){
        p.setBrush(color);p.drawPolygon(QPolygonF{{7,4},{19,12},{7,20}});
    }else if(name=="stop"){
        p.setBrush(color);p.drawRoundedRect(QRectF(5,5,14,14),2,2);
    }else if(name=="shot"){
        p.drawRoundedRect(QRectF(3,6,18,14),3,3);p.drawEllipse(QPoint(12,13),3,3);p.drawLine(9,3,15,3);
    }else if(name=="full"){
        p.translate(12,12);
        for(int i=0;i<4;i++){p.drawPolyline(QPolygonF{{-8,-3},{-8,-8},{-3,-8}});p.rotate(90);}
    }else if(name=="back")p.drawPolyline(QPolygonF{{15,5},{8,12},{15,19}});
    else if(name=="home")p.drawEllipse(QPoint(12,12),7,7);
    else if(name=="recent")p.drawRoundedRect(QRectF(5,5,14,14),3,3);
    p.end();return QIcon(img);
}
class Stage:public QWidget {
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(),Qt::black);
    }
};
class MemoryBox:public QSpinBox {
    void paintEvent(QPaintEvent *event) override {
        QSpinBox::paintEvent(event);
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#bababa"),1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.translate(width()-13,height()/2);
        p.drawPolyline(QPolygonF{{-3,-5},{0,-8},{3,-5}});
        p.drawPolyline(QPolygonF{{-3,5},{0,8},{3,5}});
    }
};
class DeviceMenu:public QComboBox {
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#adadad"),1.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.translate(width()-17,height()/2);
        p.drawPolyline(QPolygonF{{-4,-2},{0,2},{4,-2}});
    }
};
inline QString sheet() {
    return R"(
    QWidget { color:#efefef; font-size:14px; background:transparent;
        selection-color:#000;selection-background-color:#eee }
    QWidget#main, QWidget#toolbar {background:#000}
    QDialog, QMessageBox, QMenu, QComboBox QAbstractItemView {background:#0b0b0b}
    QWidget#left {background:#090909;border-right:1px solid #222}
    QWidget#nav {background:#0c0c0c;border:1px solid #272727;border-radius:19px}
    QFrame#rule {background:#242424;border:0}
    QLabel#brand {font-size:23px;font-weight:700;letter-spacing:-1px}
    QLabel#heading {font-weight:600;letter-spacing:1.6px;color:#a6a6a6;font-size:11px}
    QLabel#hint {color:#a1a1a1;font-size:12px}
    QPushButton,QLineEdit,QComboBox,QSpinBox,QPlainTextEdit {
        background:#131313;border:1px solid #272727;border-radius:9px;padding:9px 10px}
    QPushButton {font-weight:500}
    QPushButton:hover {background:#212121;border-color:#404040}
    QPushButton:pressed {background:#303030}
    QPushButton#go {background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #262626,stop:1 #141414);
        color:#fff;border:1px solid #505050;border-radius:12px;font-weight:600;padding:12px 4px}
    QPushButton#go:hover {background:#303030;border-color:#909090}
    QPushButton#sub {color:#ddd;font-size:13px;border-radius:10px;padding:10px 3px}
    QPushButton#flat {border:1px solid transparent;background:transparent;padding:4px}
    QPushButton#flat:hover {background:#222}
    QPushButton:disabled,QPushButton#go:disabled {background:#0d0d0d;color:#818181;border-color:#1d1d1d}
    QPushButton:focus,QLineEdit:focus,QComboBox:focus,QSpinBox:focus {border:1px solid #858585}
    QCheckBox {spacing:9px;color:#c5c5c5;font-size:13px}
    QCheckBox::indicator {width:13px;height:13px;border:1px solid #646464;border-radius:4px;background:#141414}
    QCheckBox::indicator:checked {background:#eee;border:2px solid #555}
    QSpinBox::up-button,QSpinBox::down-button {width:23px;border:0;background:transparent}
    QComboBox#device {background:#0c0c0c;padding:8px 26px 8px 12px;border:1px solid #222}
    QComboBox#device::drop-down {width:22px;border:none}
    QComboBox QAbstractItemView {selection-background-color:#333;selection-color:white}
    QListWidget {border:none;outline:none}
    QListWidget::item {border-radius:8px;padding:6px 5px}
    QListWidget::item:hover,QListWidget::item:selected {background:#1b1b1b;color:white}
    QScrollBar:vertical {width:5px;background:transparent}
    QScrollBar::handle:vertical {background:#444;border-radius:2px;min-height:22px}
    QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0}
    QPlainTextEdit {background:#030303;color:#c5c5c5;font-family:monospace;font-size:13px}
    QToolTip {color:white;background:#151515;border:1px solid #454545;padding:5px}
    )";
}
}
