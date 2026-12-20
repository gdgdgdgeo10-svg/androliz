#pragma once
#include <QtWidgets>

namespace Style {
inline QIcon icon(QString name, QColor color=QColor("#d4d7e5")) {
    QPixmap img(96,96);img.fill(Qt::transparent);
    QPainter p(&img);p.setRenderHint(QPainter::Antialiasing);p.scale(4,4);
    p.setPen(QPen(color,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if(name=="brand"){
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#bbff72"));p.drawRoundedRect(QRectF(0,0,24,24),7,7);
        p.setBrush(QColor("#101413"));p.drawEllipse(QPointF(11,13),6,6);
        p.drawRoundedRect(QRectF(15,5,4,14),2,2);
        p.setBrush(QColor("#bbff72"));p.drawEllipse(QPointF(11,13),2.6,2.6);
    }else if(name=="market"){
        p.setPen(Qt::NoPen);p.setBrush(QColor("#42befe"));p.drawPolygon(QPolygonF{{3,1},{14,12},{3,23}});
        p.setBrush(QColor("#60e5a0"));p.drawPolygon(QPolygonF{{3,1},{17,9},{14,12}});
        p.setBrush(QColor("#ff6771"));p.drawPolygon(QPolygonF{{3,23},{14,12},{17,15}});
        p.setBrush(QColor("#ffcc51"));p.drawPolygon(QPolygonF{{14,12},{17,9},{22,12},{17,15}});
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
        QRadialGradient g(width()*.49,height()*.45,qMax(width(),height())*.61);
        g.setColorAt(0,QColor("#333244"));g.setColorAt(1,QColor("#11131a"));
        p.fillRect(rect(),g);p.setPen(QColor(210,209,249,29));
        for(int i=10;i<width();i+=21)for(int j=10;j<height();j+=21)p.drawPoint(i,j);
    }
};
inline QString sheet() {
    return R"(
    QWidget { color:#f2f4fa; font-size:14px; background:transparent; }
    QWidget#main, QDialog, QMessageBox, QMenu, QComboBox QAbstractItemView {background:#191c24}
    QWidget#left {background:#191c24;border-right:1px solid #2c303b}
    QWidget#toolbar {background:#161820;border-bottom:1px solid #2c303b}
    QWidget#nav {background:#242730;border:1px solid #353945;border-radius:20px}
    QLabel#brand {font-size:24px;font-weight:750;letter-spacing:-1px}
    QLabel#heading {font-weight:600;font-size:15px}
    QLabel#hint {color:#b4bacb;font-size:12px}
    QPushButton,QLineEdit,QComboBox,QSpinBox,QPlainTextEdit {
        background:#242831;border:1px solid #353a48;border-radius:9px;padding:9px 10px}
    QPushButton {font-weight:500}
    QPushButton:hover {background:#313646;border-color:#485064}
    QPushButton:pressed {background:#3a4055}
    QPushButton#go {background:#baff76;border:0;color:#141b11;font-weight:650;padding:11px}
    QPushButton#go:hover {background:#d0ff9d}
    QPushButton#sub {text-align:left;padding:9px 12px}
    QPushButton#flat {border:0;background:transparent;padding:5px}
    QPushButton#flat:hover {background:#393f4e}
    QPushButton:disabled,QPushButton#go:disabled {background:#20232b;color:#858b99}
    QLineEdit:focus,QComboBox:focus {border:1px solid #a6d88c}
    QCheckBox {spacing:8px;color:#c5cbd7}
    QCheckBox::indicator {width:13px;height:13px;border:1px solid #687383;border-radius:4px;background:#1f242e}
    QCheckBox::indicator:checked {background:#baff76;border:2px solid #4d6544}
    QComboBox::drop-down {width:24px;border:0}
    QComboBox QAbstractItemView {selection-background-color:#393f4e;selection-color:white}
    QListWidget {border:none;outline:none}
    QListWidget::item {border-radius:8px;padding:6px 7px}
    QListWidget::item:hover,QListWidget::item:selected {background:#2c313c}
    QScrollBar:vertical {width:6px;background:transparent}
    QScrollBar::handle:vertical {background:#464c60;border-radius:3px;min-height:22px}
    QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0}
    QPlainTextEdit {background:#0b1019;color:#b6cadd;font-family:monospace;font-size:13px}
    QToolTip {color:white;background:#2c3240;border:1px solid #3c4656;padding:4px}
    )";
}
}
