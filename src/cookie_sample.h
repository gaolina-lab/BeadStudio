#pragma once
#include <QPainter>
#include <QPainterPath>

// A vector demonstration of the comparison handle. This is an input, not a
// stored pattern or a quality benchmark: the production importer derives all
// swatches, contour cells, transparency, bead counts and the final rendering.
inline QImage cookieSample() {
    QImage paper(960,960,QImage::Format_RGBA8888);
    paper.fill(Qt::white);
    QPainter q(&paper);
    q.setRenderHint(QPainter::Antialiasing);
    q.scale(2,2);
    QColor baked("#dfa05d"),crust("#704619"),cream("#fff6dd");
    q.setPen(QPen(crust,5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    q.setBrush(baked);
    QPainterPath shape;
    shape.moveTo(169,220);
    shape.cubicTo(95,180,65,257,117,277);
    shape.lineTo(166,292);
    shape.cubicTo(164,319,138,369,166,396);
    shape.cubicTo(193,422,228,400,235,366);
    shape.lineTo(245,366);
    shape.cubicTo(252,400,287,422,314,396);
    shape.cubicTo(342,369,316,319,314,292);
    shape.lineTo(363,277);
    shape.cubicTo(415,257,385,180,311,220);
    shape.closeSubpath();q.drawPath(shape);
    q.drawEllipse(QRectF(144,57,192,183));
    q.setPen(QPen(cream,8,Qt::SolidLine,Qt::RoundCap));
    for(int i=0;i<2;i++){
        q.save();
        if(i){q.translate(480,0);q.scale(-1,1);}
        QPainterPath icing;
        icing.moveTo(138,218);icing.cubicTo(135,230,153,236,135,246);
        icing.cubicTo(119,254,136,265,124,274);
        icing.moveTo(161,347);icing.cubicTo(175,339,173,365,190,355);
        icing.cubicTo(208,345,205,368,231,358);
        q.drawPath(icing);q.restore();
    }
    q.setBrush(QColor("#d63828"));q.setPen(QPen(crust,5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    q.save();q.translate(278,210);q.rotate(-7);q.drawRoundedRect(-17,0,35,100,13,13);q.restore();
    QPainterPath scarf;
    scarf.moveTo(164,200);scarf.quadTo(237,224,316,200);
    scarf.cubicTo(332,199,338,225,323,235);scarf.quadTo(241,266,158,235);
    scarf.cubicTo(143,229,150,198,164,200);
    q.setBrush(QColor("#e96650"));q.drawPath(scarf);
    q.setPen(Qt::NoPen);
    for(int x:{202,278}){
        q.setBrush(crust);q.drawEllipse(QPointF(x,151),10,12);
        q.setBrush(QColor("#ec967f"));q.drawEllipse(QPointF(240+(x-240)*1.55,175),16,15);
    }
    q.setBrush(cream);
    for(int y:{276,309,342})q.drawEllipse(QPointF(240,y),8,8);
    q.setPen(QPen(crust,5,Qt::SolidLine,Qt::RoundCap));
    QPainterPath smile;smile.moveTo(221,166);smile.cubicTo(225,185,255,185,259,166);
    q.setBrush(Qt::NoBrush);q.drawPath(smile);
    return paper;
}
