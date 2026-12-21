#include "../eclipse.h"
int main() {
    QImage image(960,1708,QImage::Format_RGB32);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2,2);
    paintEclipse(painter);
    painter.end();
    return image.save("assets/eclipse.png") ? 0 : 1;
}
