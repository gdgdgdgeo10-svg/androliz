#pragma once
#include <QtGui>

inline void paintEclipse(QPainter &p) {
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
}
