#pragma once
#include <QtWidgets>
#include <algorithm>
#include <cmath>

// Palette artwork uses a 150 x 111 tray and normalized cylindrical beads.
// Each tray is rasterized once per colour and display scale by the dock.
namespace DockArt {
inline QColor blend(const QColor& a,const QColor& b,double t){
    return QColor::fromRgbF(a.redF()*(1-t)+b.redF()*t,a.greenF()*(1-t)+b.greenF()*t,
                            a.blueF()*(1-t)+b.blueF()*t);
}
inline QLinearGradient ramp(QPointF a,QPointF b,const QGradientStops& stops){
    QLinearGradient g(a,b);g.setStops(stops);return g;
}
inline void rounded(QPainter& p,const QRectF& rect,double corner,const QBrush& brush){
    p.setPen(Qt::NoPen);p.setBrush(brush);p.drawRoundedRect(rect,corner,corner);
}
inline void edge(QPainter& p,const QRectF& rect,double corner,const QBrush& brush,double width){
    p.setBrush(Qt::NoBrush);p.setPen(QPen(brush,width));p.drawRoundedRect(rect,corner,corner);
}
inline void shadow(QPainter& p,const QRectF& rect,double radius,double height){
    for(int i=8;i>=0;--i){
        const double spread=height*i*.116;
        auto r=rect.translated(.53*height,.92*height).adjusted(-spread,-spread,spread,spread);
        rounded(p,r,radius+spread,QColor(40,27,16,5+(8-i)*2));
    }
}

// Tilt is the sine of the angle between the cylinder axis and the viewer.
// Both ends share the same projected ellipse. A near-horizontal bead exposes
// its cylindrical side, while an upright one shows a deep, shaded inner wall.
inline void looseBead(QPainter& p,QPointF center,QColor base,double radius,double tilt,double angle){
    p.save();p.translate(center);p.scale(radius,radius);
    const double depth=tilt*1.72, height=std::max(.15,std::sqrt(1-tilt*tilt));
    const QColor shade=blend(base,QColor("#46150a"),.46);
    const int value=qGray(base.rgb());
    const QColor inner=value>195?blend(base,QColor("#a85514"),.50):blend(base,QColor("#210705"),.62);
    const QColor mid=blend(base,Qt::white,.12);
    const QColor high=blend(base,Qt::white,.64);
    p.setPen(Qt::NoPen);
    QRadialGradient cast(.21,.29,1.52);
    cast.setColorAt(0,QColor(43,17,6,201));cast.setColorAt(.59,QColor(55,26,9,157));cast.setColorAt(1,Qt::transparent);
    p.setBrush(cast);p.drawEllipse(QPointF(.21,.29),1.52,1.52);
    p.rotate(angle);
    // Express the upper-left light source in the rotating bead's local frame.
    const auto light=QTransform().rotate(-angle).map(QPointF(-.48,-.65));
    if(depth>.015){
        const double h=depth*.5;
        QPainterPath side;
        side.moveTo(-1,-h);side.lineTo(-1,h);
        side.arcTo(QRectF(-1,h-height,2,2*height),180,180);
        side.lineTo(1,-h);side.closeSubpath();
        const double sheen=light.x()*.66;
        auto paint=ramp({-1,0},{1,0},{{0,shade},{.08,blend(shade,base,.43)},
            {.5+sheen*.48-.118,base},{.5+sheen*.48,blend(base,Qt::white,.47)},
            {.5+sheen*.48+.07,mid},{.86,base},{1,shade}});
        p.fillPath(side,paint);
        p.fillPath(side,ramp({0,-h},{0,h+height},{{0,QColor(255,249,233,34)},
            {.74,Qt::transparent},{.98,QColor(52,13,3,55)}}));
        p.setPen(QPen(QColor(255,246,222,95),.052,Qt::SolidLine,Qt::RoundCap));
        p.drawArc(QRectF(-.968,h-height,1.936,2*height-.014),192*16,142*16);
        p.setPen(QPen(QColor(255,255,252,175),.082,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(sheen,-h+height*.72),QPointF(sheen,h*.4+height*.7));
    }
    p.translate(0,-.5*depth);p.scale(1,height);
    p.setPen(Qt::NoPen);
    QRadialGradient face(light*.7,1.54);
    face.setColorAt(0,high);face.setColorAt(.23,mid);face.setColorAt(.52,base);
    face.setColorAt(.85,blend(base,shade,.68));face.setColorAt(1,shade);
    p.setBrush(face);p.drawEllipse(QPointF(),1,1);
    QRadialGradient shoulder(0,0,1.);
    shoulder.setColorAt(0,Qt::transparent);shoulder.setColorAt(.77,Qt::transparent);
    shoulder.setColorAt(.9,QColor(255,250,245,39));shoulder.setColorAt(1,QColor(73,24,1,51));
    p.setBrush(shoulder);p.drawEllipse(QPointF(),1,1);
    const double hole=.46;
    const auto surface=light*hole;
    p.setBrush(ramp(surface,-surface,{{0,inner},{.28,blend(inner,shade,.27)},
        {.7,blend(inner,base,.68)},{1,blend(base,high,.76)}}));
    p.drawEllipse(QPointF(),hole,hole);
    // Only the overlap with the far aperture is dark. The remaining crescent
    // is the lit inside of the bore, increasingly visible with inclination.
    if(depth/height<.91){
        p.save();QPainterPath bore;bore.addEllipse(QPointF(),hole,hole);p.setClipPath(bore,Qt::IntersectClip);
        p.setBrush(blend(inner,QColor("#190901"),value>202?.08:.42));
        p.drawEllipse(QPointF(.01,depth/height+.08),.428,.428);
        p.restore();
    }
    const double key=std::atan2(-light.y(),light.x())*57.295779513;
    auto gleam=[&](double r,double start,double sweep,double width,int opacity){
        p.setPen(QPen(QColor(255,255,250,opacity),width,Qt::SolidLine,Qt::RoundCap));
        p.setBrush(Qt::NoBrush);p.drawArc(QRectF(-r,-r,2*r,2*r),qRound(start*16),qRound(sweep*16));
    };
    gleam(.976,key-70,102,.041,98);
    gleam(.847,key-21,34,.080,163);
    gleam(.839,key-10,12,.141,242);
    gleam(.49,key+141,67,.05,183);
    gleam(.89,key+136,40,.043,68);
    p.restore();
}

inline void paintBin(QPainter& p,const QRectF& bounds,QColor col,bool mixed=false,bool cast=true){
    p.save();p.setRenderHint(QPainter::Antialiasing);
    p.translate(bounds.topLeft());p.scale(bounds.width()/150.,bounds.height()/111.);
    const QRectF outer(0,0,150,111),well(9,9,132,92);
    if(cast) shadow(p,outer,26,7.);
    const QColor white(255,255,252,244);
    auto acrylic=ramp({0,0},{136,111},{{0,QColor("#fffeef")},{.12,QColor("#bcc2ca")},
        {.21,QColor("#fffaf4")},{.36,QColor("#a4abb4")},{.53,QColor("#fff7ed")},
        {.73,QColor("#84888b")},{.88,QColor("#e7e0d9")},{1,QColor("#fffdf5")}});
    rounded(p,outer,26,acrylic);
    edge(p,outer,26,QColor(82,56,34,96),1.);
    rounded(p,outer.adjusted(2,2,-2,-3.4),24,blend(col,QColor("#e5dacf"),.58));
    edge(p,outer.adjusted(2.4,2.4,-2.4,-3.4),24,white,1.45);
    edge(p,outer.adjusted(5,5,-5,-6),21,QColor(65,48,41,66),2.2);
    auto floor=ramp({0,0},{110,100},{{0,blend(col,QColor("#442513"),.69)},
        {.45,blend(col,QColor("#471d0d"),.54)},{1,blend(col,QColor("#743418"),.38)}});
    rounded(p,well,17,floor);
    p.save();QPainterPath aperture;aperture.addRoundedRect(well,17,17);p.setClipPath(aperture,Qt::IntersectClip);
    QRandomGenerator rng(mixed?35u:quint32(col.rgb())^0x7065a413u);
    auto jitter=[&]{return rng.generateDouble()-.5;};
    const QColor rainbow[]={"#fa706e","#ffd064","#87d570","#73c8bb","#faa8b3","#e29c66"};
    // A scattered lower layer peeks through gaps in the pile.
    struct Cylinder { double x,y,tilt,rotation; };
    static constexpr Cylinder pile[]={
        {14,42,.86,-128},{81,94,.23,26},{115,44,.63,-82},{63,27,.4,112},{124,78,.1,13},
        {29,28,.23,9},{60,25,.09,48},{91,28,.31,71},{122,29,.19,-85},
        {25,57,.24,-11},{52,54,.15,74},{88,58,.09,-10},{123,58,.19,105},
        {28,84,.13,121},{60,85,.18,-32},{93,86,.21,50},{122,83,.085,-90}
    };
    const bool mirror=rng.bounded(2u);
    const double chaos=.035+.34*rng.generateDouble();
    int i=0;
    for(auto bead:pile){
        if(mirror)bead.x=150-bead.x;
        const auto rgb=mixed?rainbow[(i*5+1)%6]:col;
        const double tilt=rng.generateDouble()<chaos?.68+rng.generateDouble()*.278:bead.tilt;
        looseBead(p,{bead.x+jitter()*7.5,bead.y+jitter()*7.8},rgb,15.3+jitter()*1.55,
                  tilt,bead.rotation+jitter()*168);
        ++i;
    }
    const double left=45+jitter()*23,right=102+jitter()*28;
    const double y=54+jitter()*50;
    looseBead(p,{left,y},mixed?rainbow[0]:col,15.6,.938,mirror?67+jitter()*45:-58+jitter()*71);
    looseBead(p,{right,55+jitter()*47},mixed?rainbow[2]:col,15.7,.80+jitter()*.32,mirror?-107+jitter()*98:61+jitter()*90);
    // Glass disperses a sliver of the piles along the inside of the walls.
    for(int k=0;k<6;++k){
        edge(p,well.adjusted(k,k,-k,-k),17-k,QColor(53,24,13,60-k*9),1.8);
    }
    auto light=ramp({6,13},{133,85},{{0,QColor(255,255,255,91)},{.18,QColor(255,255,255,20)},
        {.37,Qt::transparent},{.88,Qt::transparent},{1,QColor(255,254,242,45)}});
    rounded(p,well,17,light);
    p.restore();
    edge(p,well.adjusted(-.9,-.9,.9,.9),18,QColor(255,255,255,151),1.55);
    auto reflection=ramp({4,1},{129,110},{{0,Qt::white},{.13,QColor(255,255,255,88)},
        {.27,Qt::transparent},{.63,QColor(255,255,255,100)},{.78,Qt::transparent},{1,Qt::white}});
    edge(p,outer.adjusted(4.6,4.6,-4.6,-5.9),22,reflection,2.35);
    edge(p,outer.adjusted(.75,.75,-.75,-1.),25,reflection,1.2);
    p.setPen(QPen(white,1.55,Qt::SolidLine,Qt::RoundCap));
    p.drawLine(QPointF(28,1.7),QPointF(73,1.7));
    p.drawLine(QPointF(83,106.8),QPointF(122,106.8));
    p.drawLine(QPointF(4,34),QPointF(4,64));
    p.restore();
}
}
