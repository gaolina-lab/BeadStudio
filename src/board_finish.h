#pragma once
#include "board_art.h"

// All finishing guides live inside the original board window.
namespace FinishArt {

inline QString instruction(Stage stage){
    switch(stage){
    case Stage::Covering:return QStringLiteral("按住橙色拉片，向右铺纸");
    case Stage::Heating:return QStringLiteral("按住鼠标，来回熨烫");
    case Stage::Peeling:return QStringLiteral("按住橙色拉片，向右揭纸");
    case Stage::Lifting:return QStringLiteral("按住对比熨烫前后，点击成品取下");
    default:return {};
    }
}

inline QPushButton* button(QWidget *parent,bool take){
    auto *b=new QPushButton(parent);
    b->setObjectName(take?"takePiece":"compareBefore");
    b->setAccessibleName(take?"取下作品":"按住查看熨烫前的样子");
    b->setToolTip(take?"取下成品并保存到相册":"按住看熨烫前，松开看熨烫后");
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    b->setStyleSheet(QStringLiteral(R"(
        QPushButton {border:1px solid #c39867;border-bottom-width:2px;
            border-radius:10px;color:#604025;font-weight:600;font-size:13px;padding:0;
            background:qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #fffef9,stop:1 #ffe4bd);}
        QPushButton:hover {background:#fff9ec;border-color:#98652b;}
        QPushButton:pressed {background:#f6d3a2;border-color:#a27347;}
        QPushButton#takePiece {background:qlineargradient(x1:0, y1:0, x2:0,y2:1,stop:0 #568f82,stop:1 #27594f);
            color:white;border-color:#27594f;}
        QPushButton#takePiece:hover {background:#32695c;}
        QPushButton#takePiece:pressed {background:#244b43;}
        QPushButton:focus {border:2px solid #11759a;}
    )"));
    b->hide();
    return b;
}

struct Pull {
    QRectF tab,caption;
    QString text;
    QRectF box()const{return tab.united(caption);}
};

// One geometry for drawing and input. Keep the entire message draggable and
// move it to the other side of the grip as the paper reaches the right edge.
inline Pull pull(QSize size,QRectF track,double progress,bool peel,bool dragging){
    const auto h=size.width()<270?32.:38.;
    const auto mid=QPointF(std::clamp(track.left()+progress*track.width(),14.+h/2,
                          std::max(14.+h/2,size.width()-14.-h/2)),track.top()+h/2-5);
    const QRectF tab(mid.x()-h/2,mid.y()-h/2,h,h);
    const auto left=tab.left()-12,right=size.width()-tab.right()-12;
    const bool after=right>=166||right>=left;
    const auto room=after?right:left;
    QString text;
    if(dragging)text=QString::number(qRound(progress*100))+"%";
    else if(room>=160)text=peel?"揭纸 · 按住向右拖动":"铺纸 · 按住向右拖动";
    else if(room>=105)text=peel?"向右拖动揭纸":"向右拖动铺纸";
    else text=room>=72?"向右拖动":"右拖";
    const auto width=std::min(room,dragging?54.:text.size()*(h<36?13.:15.)+23.);
    return {tab,{after?tab.right():tab.left()-width,tab.top(),width,h},text};
}

inline void sheet(QPainter& p,QRectF track,double fraction,bool peel){
    using namespace BeadArt;
    p.save();
    auto r=track.adjusted(-8,-8,8,8);
    const double edge=track.left()+track.width()*fraction;
    if(peel)r.setLeft(edge);else r.setRight(edge);
    const double fold=std::min(17.,r.width()*.8);
    QPainterPath page;
    page.addRoundedRect(r,4,4);
    p.setPen(Qt::NoPen);
    for(int i=1;i<7;++i)p.fillPath(page.translated(i*.4,i*.85),QColor(96,61,28,10));
    p.setPen(QPen(QColor(255,255,250,250),1.55));
    p.setBrush(gradient(r.topLeft(),r.bottomRight(),{
        {0,QColor(255,254,247,142)},{.48,QColor(255,251,241,68)},{1,QColor(252,249,234,125)}}));
    p.drawPath(page);
    p.setClipPath(page,Qt::IntersectClip);
    const auto far=edge+(peel?fold:-fold);
    p.fillRect(r,gradient({edge,0},{far,0},{
        {0,QColor(145,95,47,102)},{.12,QColor(255,255,250,238)},
        {.36,QColor(255,255,248,146)},{.72,QColor(242,231,208,42)},{1,Qt::transparent}}));
    p.setPen(QPen(QColor(255,255,244,195),1.25));
    p.drawLine(r.topLeft()+QPointF(2,3),r.topRight()+QPointF(-2,3));
    if(peel){
        QPainterPath flap;
        flap.addPolygon(QPolygonF{r.topLeft(),r.topLeft()+QPointF(34,0),r.topLeft()+QPointF(0,45)});
        p.fillPath(flap,gradient(r.topLeft(),r.topLeft()+QPointF(21,25),{
            {0,QColor("#fffdf0")},{.7,QColor("#f5ebd8")},{1,QColor("#cb9b66")}}));
    }
    p.restore();
}

inline void pullGuide(QPainter& p,const Pull& item,double end,double phase,bool active,bool drag){
    using namespace BeadArt;
    p.save();
    const auto t=item.tab;
    const auto center=t.center();
    const auto box=item.box();
    const double start=box.right()+9;
    const double y=center.y();
    const bool animate=phase>=0;
    const double pulse=animate?.5-.5*std::cos(phase*6.2831853):0.;
    if(end>start+22){
        // The pale under-stroke keeps the track legible over dark artwork.
        for(int layer=0;layer<2;++layer){
            p.setPen(QPen(layer?QColor("#b55b27"):QColor(255,251,235,215),
                         layer?2.:4.,Qt::DashLine,Qt::RoundCap));
            p.drawLine(QPointF(start,y),QPointF(end-10,y));
        }
        p.setPen(QPen(QColor("#ab4f22"),3,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{end-12,y-6},{end-5,y},{end-12,y+6}});
        if(animate){
            const auto x=start+(end-start-14)*phase;
            disk(p,x,y,6,QColor(255,253,239,220));disk(p,x,y,4,QColor("#ee742d"));
        }
    }
    p.setPen(Qt::NoPen);
    for(int i=1;i<=4;i++){
        p.setBrush(QColor(67,38,18,25));
        p.drawRoundedRect(box.adjusted(-i*.45,2-i*.32,i*.45,2+i*.55),13,13);
    }
    p.setPen(QPen(QColor(255,247,222,242),1.4));
    p.setBrush(gradient(box.topLeft(),box.bottomLeft(),{{0,QColor("#416f65")},{1,QColor("#234d45")}}));
    p.drawRoundedRect(box,12,12);
    QFont font=p.font();font.setWeight(QFont::DemiBold);font.setPixelSize(t.height()<36?13:15);
    p.setFont(font);p.setPen(QColor("#fffef8"));p.drawText(item.caption,Qt::AlignCenter,item.text);
    if(animate||active){
        const auto grow=2.+5.*pulse;
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(254,140,49,qRound(185-105*pulse)),2.5));
        p.drawRoundedRect(t.adjusted(-grow,-grow,grow,grow),12+grow,12+grow);
    }
    p.setPen(QPen(QColor("#fff8dc"),1.6));
    p.setBrush(gradient(t.topLeft(),t.bottomLeft(),{{0,QColor(active?"#ffce82":"#ffbc63")},
        {.5,QColor("#f28037")},{1,QColor(drag?"#ad3e13":"#d95921")}}));
    p.drawRoundedRect(t.adjusted(.25,.25,-.25,-.25),11,11);
    p.setPen(QPen(Qt::white,2.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    for(double dx:{-6.,1.}){
        const auto a=center+QPointF(dx-1.+pulse*2.,0);
        p.drawPolyline(QPolygonF{a+QPointF(0,-5.7),a+QPointF(5.4,0),a+QPointF(0,5.7)});
    }
    p.restore();
}

inline void heatGuide(QPainter& p,QSize size,bool above,int done,int total,bool pressing,bool marked){
    p.save();
    const bool compact=size.width()<285;
    const int percent=total?done*100/total:0;
    const auto text=marked?(compact?"补熨亮圈处":QString("补熨亮圈附近")):
        pressing?(compact?"来回熨烫":"来回移动熨斗"):compact?"按住熨烫":"按住豆子，来回熨烫";
    const double width=std::min(size.width()-24.,compact?153.:226.);
    const double h=compact?32.:38.;
    const QRectF r((size.width()-width)*.5,above?12.:size.height()-h-12,width,h);
    p.setPen(Qt::NoPen);p.setBrush(QColor(66,31,14,64));p.drawRoundedRect(r.translated(1,2),12,12);
    p.setPen(QPen(QColor(255,252,229,241),1.15));p.setBrush(QColor(33,74,66,249));
    p.drawRoundedRect(r,12,12);
    QFont font=p.font();font.setWeight(QFont::DemiBold);font.setPixelSize(compact?12:14);
    p.setFont(font);p.setPen(QColor("#fffef7"));
    p.drawText(r.adjusted(12,0,-42,-5),Qt::AlignLeft|Qt::AlignVCenter,text);
    p.setPen(QColor("#ffcf88"));
    p.drawText(r.adjusted(0,0,-12,-5),Qt::AlignRight|Qt::AlignVCenter,QString::number(percent)+"%");
    const auto a=r.bottomLeft()+QPointF(13,-7);
    const auto bar=QPointF(width-26,0);
    p.setPen(QPen(QColor("#78978d"),3.4,Qt::SolidLine,Qt::RoundCap));p.drawLine(a,a+bar);
    if(done>0&&total>0){
        p.setPen(QPen(QColor("#ffad52"),3.4,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(a,a+bar*(double(done)/total));
    }
    p.restore();
}
} // namespace FinishArt
