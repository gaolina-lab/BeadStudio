#pragma once
#include "board_art.h"
#include <cmath>

namespace BeadArt {

// Drop shadows stay on the lower right of the screen, including when a
// tool turns at an edge to keep its handle on the board.
inline void toolShadow(QPainter& p,const QPainterPath& shape,double distance){
    p.save();
    const auto inverse=p.transform().inverted();
    const auto offset=inverse.map(QPointF(distance*.6,distance))-inverse.map(QPointF());
    for(int k=6;k>=1;--k)
        p.fillPath(shape.translated(offset*(k/6.)),QColor(68,33,15,13+(6-k)*3));
    p.restore();
}

// Project a small penumbra onto the desk. The offset is specified in screen
// axes so the light stays in the same place when the tool turns at an edge.
inline void handShadow(QPainter& p,const QPainterPath& shape,double amount,int strength=12) {
    const auto inverse=p.transform().inverted();
    const auto unit=std::sqrt(std::abs(p.transform().determinant()));
    const auto delta=inverse.map(QPointF(.68*amount,amount)*unit)-inverse.map(QPointF());
    const int blur=std::max(1,qRound(amount*.49));
    const int pad=3*blur+1;
    // The silhouette is small (roughly 145 x 45) and independent of screen
    // orientation. Cache the filtered mask while the tool travels or pivots.
    struct Cache {QPainterPath path;QImage image;int radius=0,weight=0;};
    static thread_local Cache cache;
    const auto rect=shape.boundingRect().toAlignedRect().adjusted(-pad,-pad,pad,pad);
    if(blur!=cache.radius||cache.weight!=strength||cache.path!=shape){
        cache.radius=blur;cache.weight=strength;cache.path=shape;
        const int w=rect.width(),h=rect.height();
        QImage mask(w,h,QImage::Format_ARGB32_Premultiplied);
        mask.fill(Qt::transparent);
        QPainter layer(&mask);layer.setRenderHint(QPainter::Antialiasing);
        layer.translate(-rect.topLeft());layer.fillPath(shape,QColor(0,0,0,strength*13));layer.end();
        QVector<uchar> alpha(w*h),tmp(w*h);
        auto *pixels=reinterpret_cast<QRgb*>(mask.bits());
        for(int i=0;i<w*h;++i)alpha[i]=qAlpha(pixels[i]);
        auto filter=[blur](const QVector<uchar>&src,QVector<uchar>&dst,int rows,int cols){
            for(int row=0;row<rows;++row){
                const auto *line=src.constData()+row*cols;
                int sum=0;
                for(int x=-blur;x<cols;++x){
                    if(x+blur<cols)sum+=line[x+blur];
                    if(x>blur)sum-=line[x-blur-1];
                    if(x>=0)dst[x*rows+row]=uchar((sum+blur)/(2*blur+1));
                }
            }
        };
        for(int pass=0;pass<3;++pass){
            filter(alpha,tmp,h,w);filter(tmp,alpha,w,h);
        }
        for(int i=0;i<w*h;++i)pixels[i]=qPremultiply(qRgba(23,29,23,alpha[i]));
        cache.image=std::move(mask);
    }
    p.save();p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QPointF(rect.topLeft())+delta,cache.image);
    p.restore();
}

// The empty jaws meet either side of the pointer. Both arms are swept back
// from the tips, leaving a bent nose and a single brushed-steel spring.
inline void tweezer(QPainter& p,int held,QColor col,double opening=-1.,double radius=6.9,
                    double lift=1.,double shine=0.,double angle=0.){
    p.save();p.setRenderHint(QPainter::Antialiasing);
    const double gap=opening<0?(held?radius-.25:3.45):opening;
    const double bend=-6.9;
    const double nose=gap*.62+1.52;
    const double upper=bend-5.75,lower=bend+5.75;
    const auto steel=gradient({0,upper},{0,lower},{{0,QColor("#fafafa")},{.06,QColor("#ffffff")},
        {.14,QColor("#ad9f97")},{.32,QColor("#d2caca")},{.52,QColor("#aaa29f")},
        {.8,QColor("#dbd4cf")},{.92,QColor("#f5eadd")},{1,QColor("#716255")}});
    QPainterPath spring;
    spring.moveTo(-1.55,-gap);
    spring.lineTo(13.8,bend-nose-1.48);
    spring.quadTo(15.3,bend-nose-1.95,18.,bend-nose-1.97);
    spring.cubicTo(29.,bend-nose-1.9,42.,upper,58.,upper);
    spring.lineTo(112.9,upper);
    spring.cubicTo(120.25,upper,120.25,lower,112.9,lower);
    spring.lineTo(59.,lower);
    spring.cubicTo(38.,lower,27.,bend+nose+1.53,17.,bend+nose+1.53);
    spring.quadTo(16.,bend+nose+1.5,14.7,bend+nose+2.2);
    spring.lineTo(1.47,gap+.15);
    spring.quadTo(1.1,gap+.2,1.36,gap-.04);
    spring.lineTo(13.6,bend+nose-.59);
    spring.cubicTo(16.5,bend+nose-1.47,28.,bend+nose-2.25,46.,bend+.33);
    spring.lineTo(46.,bend-.54);
    spring.cubicTo(30.,bend-nose+2.12,20.,bend-nose+1.,15.,bend-nose+.87);
    spring.lineTo(-1.51,-gap+.17);
    spring.quadTo(-1.92,-gap+.16,-1.55,-gap);
    spring.closeSubpath();
    spring.addRoundedRect(QRectF(101.8,bend-1.94,10.6,3.88),1.94,1.94);
    handShadow(p,spring,1.7+lift*4.15);
    if(held){
        p.save();
        p.rotate(-angle);p.scale(radius/47.,radius/47.);
        bead(p,col);
        p.restore();
    }
    // The bevel, side wall and highlight are separate from the hairline
    // brush marks on the face. This keeps silhouettes legible at cursor size.
    // The ground tips are almost paper-thin. Only the handle shows a sidewall.
    auto shadowFace=QTransform().shear(0.,.0084).map(spring);
    p.setPen(QPen(QColor(63,49,41,135),.24,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(QColor("#66564b"));p.drawPath(shadowFace);
    p.fillPath(QTransform().shear(0.,.0046).map(spring),QColor("#c1ac9d"));
    p.setPen(QPen(QColor(86,77,70,111),.24,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.setBrush(steel);p.drawPath(spring);
    p.save();p.setClipPath(spring,Qt::IntersectClip);
    auto grain=gradient({17,0},{121,0},{{0,QColor(246,251,255,78)},
        {.13,QColor(83,67,59,107)},{.26,QColor(103,81,70,118)},
        {.58,QColor(255,247,247,63)},{.75,QColor(250,235,229,51)},{1,QColor(127,110,101,115)}});
    p.fillRect(spring.boundingRect(),grain);
    for(int i=0;i<200;++i){
        const double x=18+i*.52;
        p.setPen(QPen(QColor(64,48,37,8+(i*17)%20),.18));
        p.drawLine(QPointF(x,upper),QPointF(x+.29,lower));
    }
    auto rail=[&](QPointF a,QPointF b,int opacity,double width){
        p.setPen(QPen(QColor(255,255,255,opacity),width,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(a,b);
    };
    // Two bevels along each bent jaw reflect a narrow white strip and a
    // contrasting band from the desk. The facet is pointed at the contact.
    p.setPen(Qt::NoPen);
    p.setBrush(gradient({0,0},{16,0},{{0,QColor("#594c43")},{.64,QColor("#8c837c")},{1,QColor("#a3968e")}}));
    p.drawPolygon(QPolygonF{{-1.6,-gap+.1},{15,bend-nose-.39},{15,bend-nose+1.16}});
    p.drawPolygon(QPolygonF{{1.3,gap+.04},{14.6,bend+nose+.6},{14.7,bend+nose+2.38}});
    rail({15,bend-nose-1.49},{46,upper+.36},229,.58);
    rail({1.4,gap+.01},{14.7,bend+nose-.35},247,.42);
    rail({-.8,-gap-.19},{14.7,bend-nose-1.13},250,.43);
    rail({15,bend+nose+.18},{43,bend+1.2},211,.5);
    rail({40,upper+.37},{112,upper+.37},235,.7);
    rail({69,lower-.31},{112,lower-.31},206,.45);
    rail({104,bend+2.37},{110,bend+2.37},254,.73);
    if(shine>0){
        const auto x=19+shine*117;
        p.fillRect(spring.boundingRect(),gradient({x-12,upper},{x+12,lower},
                   {{0,Qt::transparent},{.5,QColor(255,255,251,144)},{1,Qt::transparent}}));
    }
    p.restore();
    // Rounded, slightly raised ivory thumb rest.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(82,52,33,105));p.drawRoundedRect(QRectF(47.4,bend-3.5,41.7,9.26),4.58,4.58);
    p.setBrush(QColor("#af794b"));p.drawRoundedRect(QRectF(47,bend-4.08,41.6,9.21),4.57,4.57);
    p.setPen(QPen(QColor(139,103,61,155),.32));
    p.setBrush(gradient({0,bend-4.69},{0,bend+4.42},{{0,QColor("#fffefa")},{.18,QColor("#fff6e5")},
        {.34,QColor("#ffedd3")},{.7,QColor("#ffe6c4")},{.92,QColor("#f6d4a7")},{1,QColor("#e2b883")}}));
    p.drawRoundedRect(QRectF(46.6,bend-4.73,41.55,9.04),4.52,4.52);
    p.setPen(QPen(QColor(255,255,255,239),.71,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(51,bend-4.15),QPointF(79,bend-4.15));
    p.restore();
}

inline void tube(QPainter& p,const Tool& tool,QColor col,double shift) {
    p.save();p.setRenderHint(QPainter::Antialiasing);
    const auto blush=gradient({0,-10},{0,10},{{0,QColor("#db8a88")},{.05,QColor("#ffdee1")},
        {.17,QColor("#ffedeb")},{.35,QColor("#ffc3c8")},{.6,QColor("#f496a0")},
        {.88,QColor("#cf7279")},{1,QColor("#ed9f9d")}});
    const auto metal=gradient({0,-2.7},{0,2.7},{{0,QColor("#766459")},{.2,QColor("#fffdfa")},
        {.33,QColor("#e4e1df")},{.55,QColor("#a3a2a2")},{.73,QColor("#6c6660")},{1,QColor("#504236")}});
    const auto diameter=std::min(10.3,81./std::max(1,tool.cap));
    const auto length=std::max(60.,diameter*tool.cap)+3;
    const auto cap=length+39;
    const auto rim=QColor(122,80,67,116);
    QPainterPath cast;
    cast.addRoundedRect(QRectF(8,-8,cap+10,17),8,8);
    handShadow(p,cast,8.,8);
    // The steel nozzle is narrower than the surrounding ferrule.
    p.setPen(QPen(QColor(82,65,53,217),.35));p.setBrush(metal);
    p.drawRoundedRect(QRectF(0,-1,9,2),1,1);
    QPainterPath nozzle;nozzle.moveTo(5,-2);nozzle.lineTo(13,-3);nozzle.lineTo(13,3);
    nozzle.lineTo(5,2);nozzle.closeSubpath();p.drawPath(nozzle);
    p.setPen(QPen(QColor(255,255,255,229),.51,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(1,-.54),QPointF(4.2,-.54));p.drawLine(QPointF(6,-1.25),QPointF(10,-1.62));
    p.setPen(QPen(rim,.4));p.setBrush(gradient({0,-5},{0,5},
        {{0,QColor("#f6ccd1")},{.25,QColor("#fff0ea")},{.6,QColor("#d48d8d")},{1,QColor("#86574f")}}));
    p.drawRoundedRect(QRectF(10,-4.8,9,9.6),1.6,1.6);
    // Back wall of a clear acrylic cylinder. Only the two thick side edges
    // are opaque. The desktop and the individual loaded beads remain visible.
    const QRectF shell(36,-10.1,length+4,20.2);
    p.setPen(QPen(QColor(122,102,88,170),.52));
    p.setBrush(gradient({0,-10},{0,10},{{0,QColor(255,255,255,210)},{.09,QColor(163,176,178,143)},
        {.22,QColor(242,253,255,32)},{.55,QColor(223,245,255,6)},
        {.82,QColor(242,246,237,25)},{.93,QColor(103,98,92,117)},{1,QColor(255,250,245,215)}}));
    p.drawRoundedRect(shell,2.4,2.4);
    p.save();p.setClipRect(QRectF(38,-9,length+2,18),Qt::IntersectClip);
    for(int i=0;i<tool.held;i++){
        p.save();p.translate(39+(i+.5+shift)*diameter,-.4);
        p.scale(diameter/100.,diameter/100.);
        QRadialGradient contact(6,18,58);contact.setColorAt(0,QColor(66,36,18,170));contact.setColorAt(.7,QColor(56,27,16,111));contact.setColorAt(1,Qt::transparent);
        disk(p,6,18,58,contact);
        bead(p,col);p.restore();
    }
    p.restore();
    p.setPen(Qt::NoPen);
    p.setBrush(gradient({0,-9.8},{0,9.8},{{0,QColor(255,255,252,182)},
        {.1,QColor(250,220,208,30)},{.18,QColor(255,255,255,113)},{.24,QColor(255,255,255,11)},
        {.44,Qt::transparent},{.58,QColor(255,250,230,5)},{.91,QColor(255,255,255,121)},{1,Qt::transparent}}));
    p.drawRoundedRect(shell,2.3,2.3);
    auto line=[&](double x1,double x2,double y,double width,QColor c){
        p.setPen(QPen(c,width,Qt::SolidLine,Qt::RoundCap));p.drawLine(QPointF(x1,y),QPointF(x2,y));
    };
    line(38,cap,-9.4,1.12,QColor(255,255,252,238));
    line(38,cap,-8.4,.45,QColor(124,100,89,105));
    line(44,cap-3,-5.9,.75,QColor(255,255,252,149));
    line(38,cap,8.2,.7,QColor(255,249,239,233));
    line(39,cap,9.5,.72,QColor(96,67,50,102));
    auto collar=gradient({0,-10},{0,10},{{0,QColor("#f5dec9")},{.18,QColor("#fffdf7")},
        {.46,QColor("#fff0d7")},{.79,QColor("#ffe5c6")},{1,QColor("#be905f")}});
    QRadialGradient capPaint(QPointF(cap+13,-6.2),17.);
    capPaint.setStops({{0,QColor("#fff7ed")},{.19,QColor("#ffd1cc")},{.55,QColor("#ffabb6")},
        {.83,QColor("#e6848a")},{1,QColor("#b9696b")}});
    p.setPen(QPen(rim,.35));p.setBrush(capPaint);
    p.drawRoundedRect(QRectF(cap+1,-10.15,20.6,20.3),10,10);
    disk(p,cap+13,-5.9,1.3,QColor(255,255,255,185));
    p.setPen(QPen(rim,.5));p.setBrush(collar);
    p.drawRoundedRect(QRectF(cap,-10.4,9.4,20.8),1.1,1.1);
    line(cap+.6,cap+8.8,-9.1,.7,QColor(255,255,247,222));
    p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor(130,86,58,101),.62));
    p.drawLine(QPointF(cap-1,-9.2),QPointF(cap-1,9.3));
    // Bell-shaped silicone grip. Each softly raised rib follows the taper.
    p.setPen(QPen(rim,.36));p.setBrush(blush);
    QPainterPath grip;grip.moveTo(15,-5.7);
    grip.cubicTo(23,-9,30,-10.2,40,-10.4);
    grip.lineTo(40,10.4);grip.cubicTo(30,10.2,23,9,15,5.7);grip.closeSubpath();
    p.drawPath(grip);
    for(int i=0;i<10;i++){
        const double x=15.7+i*2.55,h=10.65-4.45*std::pow((9.-i)/9.,2.);
        const auto box=QRectF(x-1.05,-h,3.15,2*h);
        p.setBrush(blush);p.setPen(QPen(QColor(177,97,91,87),.35));p.drawRoundedRect(box,1.56,1.56);
        p.setPen(QPen(QColor(255,255,247,150),.54,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(x-.67,-h+1.45),QPointF(x-.67,h*.48));
        p.setPen(QPen(QColor(177,68,71,72),.48));
        p.drawLine(QPointF(x+1.18,-h*.4),QPointF(x+1.18,h-1.15));
    }
    p.restore();
}

// Gesture 0 is a short idle settle, 1 grips a bead, 2 lets go. A still
// frame (including reduced motion) is requested by passing elapsed >= 1000.
inline void toolCursor(QPainter& q,const Work& w,QPointF pt,QSize bounds,bool pressing,double shift,
                       int gesture=0,double elapsed=1500.,double *lastAngle=nullptr){
    q.save();
    const auto& t=w.tool;
    const auto col=t.held?w.pattern.palette.at(t.color):QColor();
    q.translate(pt);
    const double size=std::clamp(std::max(bounds.width(),bounds.height())/320.,.42,1.);
    if(t.cap!=1){
        // The nozzle always faces upper left. At an edge let the barrel
        // clip, keeping the steel tip visible without mirroring the pen.
        q.scale(size,size);
        q.rotate(34);
        const auto gap=pressing?5.:std::clamp(w.cell*.56,12.,30.)+3*shift;
        const auto room=std::min(bounds.width()-pt.x(),bounds.height()-pt.y())/size;
        q.translate(std::min(gap,std::max(5.,room-13.)),0);
        tube(q,t,col,shift);
        q.restore();
        return;
    }

    // Keep the contact point on the active cell. Prefer a naturally raised
    // right-hand grip. At an edge pivot around the jaws, never the handle.
    const double right=std::max(0.,bounds.width()-pt.x()-13);
    const double up=std::max(0.,pt.y()-13);
    const double reach=122*size;
    const double deg=180./3.141592653589793;
    auto smooth=[](double u){u=std::clamp(u,0.,1.);return u*u*(3.-2.*u);};
    const bool moving=elapsed>=0&&elapsed<980.;
    const double towardTop=smooth(1.-up/(reach*.93));
    const double towardRight=smooth(1.-right/(reach*1.08));
    double heading=-43.+46.*towardTop-85.*towardRight;
    if(towardTop>0 && towardRight>0){
        // At the upper-right corner continue around the short side. Choose
        // the quadrant with space rather than mirroring one axis in place.
        const double corner=smooth(1.-std::hypot(right,up)/reach);
        const double target=right>up?80.:-173.;
        heading+=std::remainder(target-heading,360.)*corner;
    }
    if(lastAngle){
        const double delta=std::remainder(heading-*lastAngle,360.);
        if(moving&&std::abs(delta)>1)
            heading=*lastAngle+std::clamp(delta*.46,-24.,24.);
        *lastAngle=std::remainder(heading,360.);
    }
    const double u=moving?elapsed/980.:1.;
    const double breath=std::sin(2*3.141592653589793*u)*std::pow(1.-u,2);
    const double grip=gesture==1?1.-smooth(elapsed/127.):0.;
    const double release=gesture==2?1.-smooth(elapsed/240.):0.;
    const double rebound=gesture==2?std::sin(3.141592653589793*smooth(elapsed/215.)):0.;
    const double angle=heading+breath*3.4-grip*2.5+rebound*2.8;
    const double horizontal=std::cos(angle/deg),vertical=std::sin(angle/deg);
    const double length=std::min((horizontal>0?right:std::max(0.,pt.x()-13))/(.0001+std::abs(horizontal)),
        (vertical<0?up:std::max(0.,bounds.height()-pt.y()-13))/(.0001+std::abs(vertical)));
    const double scale=std::clamp(length/122.,.38,size);
    const double radius=std::clamp(w.cell*.365/scale,4.7,10.);
    const double open=3.65+breath*1.7;
    // An empty pair opens around the bead on press, then closes as the
    // bead is lifted. Loaded jaws remain closed until the release event.
    const double gap=t.held?radius-.4+grip*2.9:
        pressing?radius+2.5:open+release*(radius-open)+rebound*3.9;
    const double height=pressing?0.:1.-std::max(grip,release)+breath*.3;
    q.rotate(angle);q.scale(scale,scale);
    q.translate(2.6*rebound,0);
    tweezer(q,t.held,col,gap,radius,height,moving?u:0.,angle);
    q.restore();
}

inline void iron(QPainter& p,QPointF pt,double radius,bool pressing){
    p.save();
    p.translate(pt);
    p.setPen(QPen(QColor(230,113,61,184),1.25,Qt::DashLine));
    p.setBrush(QColor(250,140,90,pressing?65:21));
    p.drawEllipse(QPointF(),radius,radius);
    const double sz=std::clamp(radius/49.,.55,1.4);
    p.scale(sz,sz);p.rotate(-25);
    QPainterPath base;
    base.moveTo(0,-40);base.cubicTo(-17,-29,-26,-8,-26,23);
    base.quadTo(-27,30,-17,31);base.lineTo(17,31);
    base.quadTo(27,30,26,23);base.cubicTo(26,-8,17,-29,0,-40);
    base.closeSubpath();
    p.setPen(Qt::NoPen);
    toolShadow(p,base,pressing?2.5:6.);
    p.setPen(QPen(QColor(104,83,68,198),1.15));
    p.setBrush(gradient({-27,0},{25,0},{{0,QColor("#877c78")},{.18,QColor("#fffdf8")},
        {.5,QColor("#b7b5b5")},{.78,QColor("#f1ede5")},{1,QColor("#817268")}}));
    p.drawPath(base);
    p.scale(.91,.91);p.translate(0,-2);
    p.setPen(QPen(QColor(255,249,240),1.3));
    p.setBrush(gradient({-21,0},{23,0},{{0,QColor("#ffe2c4")},{.4,QColor("#fff9f1")},{1,QColor("#e9bc9c")}}));
    p.drawPath(base);
    disk(p,1.2,7.4,17.7,QColor(94,62,47,65));
    disk(p,0,6,17,gradient({-17,0},{17,0},{{0,QColor("#84bdb3")},{.4,QColor("#e6fff6")},{1,QColor("#4c8175")}}));
    disk(p,0,6,14,QColor("#ffe6cc"));
    for(int sign:{-1,1})for(int n=0;n<3;++n){
        disk(p,sign*(17.+n*.98),-1+n*4.,1.3,QColor(251,242,226));
        disk(p,sign*(17.+n*.98),-1.5+n*4.,1.1,QColor(143,97,64,165));
    }
    disk(p,0,-23,3.6,QColor(140,85,51,180));
    disk(p,0,-23,2.8,pressing?QColor("#ff743e"):QColor("#cf9585"));
    disk(p,-.75,-24,.92,QColor("#fff7dc"));
    p.setBrush(QColor(69,55,37,79));
    p.drawRoundedRect(QRectF(-7,-13,18,42),8,8);
    p.setBrush(gradient({-9,0},{10,0},{{0,QColor("#376e69")},{.14,QColor("#9ccdc2")},
        {.23,QColor("#e2fff5")},{.44,QColor("#9cd3c8")},{.93,QColor("#5f9a8f")},{1,QColor("#346e64")}}));
    p.setPen(QPen(QColor(39,103,97,173),1));
    p.drawRoundedRect(QRectF(-9,-16,18,43),8,8);
    p.setPen(QPen(QColor(255,255,255,186),1.34,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(-4.2,-10),QPointF(-4.2,11));
    p.restore();
}

} // namespace BeadArt
