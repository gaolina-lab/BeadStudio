#pragma once
#include "model.h"
#include <cmath>

namespace BeadArt {

inline QColor mix(QColor a,QColor b,double u) {
    return QColor(qRound(a.red()+(b.red()-a.red())*u),
                  qRound(a.green()+(b.green()-a.green())*u),
                  qRound(a.blue()+(b.blue()-a.blue())*u));
}

inline QColor alpha(QColor c,int opacity) { c.setAlpha(opacity); return c; }

inline void disk(QPainter &p, double x, double y, double radius, const QBrush& brush) {
    p.setPen(Qt::NoPen); p.setBrush(brush);
    p.drawEllipse(QPointF(x,y),radius,radius);
}

inline QLinearGradient gradient(QPointF a, QPointF b, const QGradientStops &stops) {
    QLinearGradient g(a,b); g.setStops(stops); return g;
}

// A shadow has a much larger footprint than its casting bead. Draw these in
// a separate pass beneath ALL bodies so that adjacent beads share a penumbra.
inline const QImage& castShadow(int unit){
    static thread_local QCache<int,QImage> shadows(1536);
    unit=std::clamp(unit,4,96);
    if(auto *cached=shadows.object(unit))return *cached;
    auto *img=new QImage(3*unit,3*unit,QImage::Format_ARGB32_Premultiplied);
    const auto falloff=[](double x,double y,double radius,double blur){
        const double edge=(std::hypot(x,y)-radius)/blur;
        return .5-.5*std::tanh(edge);
    };
    for(int j=0;j<img->height();++j){
        auto *row=reinterpret_cast<QRgb*>(img->scanLine(j));
        const double y=(j+.5)/unit-1.5;
        for(int i=0;i<img->width();++i){
            const double x=(i+.5)/unit-1.5;
            const auto contact=falloff(x-.055,y-.085,.479,.085);
            const auto cast=falloff(x-.21,y-.28,.475,.285);
            const auto ambient=falloff(x-.38,y-.45,.50,.355);
            const auto amount=1.-(1.-contact*.47)*(1.-cast*.38)*(1.-ambient*.285);
            row[i]=qPremultiply(qRgba(97,47,12,qRound(255*amount)));
        }
    }
    shadows.insert(unit,img,1+int(img->sizeInBytes()/1024));
    return *img;
}

// The top face, refracting wall and foot are separate contours. Local
// reflections follow the rounded corners instead of tinting the entire plate.
inline void plate(QPainter &p,QRectF r,double rad) {
    if(r.width()<6||r.height()<6)return;
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    rad=std::min({rad,r.width()*.33,r.height()*.33});
    const auto size=std::clamp(rad/36.,.24,1.);
    const auto contour=[&](double inset,double rise=0.){
        QPainterPath path;
        const auto box=r.adjusted(inset*size,(inset-rise*.25)*size,-inset*size,-(inset+rise)*size);
        const double radius=std::max(.5,rad-inset*size);
        path.addRoundedRect(box,radius,radius);
        return path;
    };
    const auto foot=contour(0.);
    const auto lip=contour(1.1,6.6);
    const auto inner=contour(11.6,5.4);
    QPainterPath exterior;
    exterior.addRect(r.adjusted(-10,-10,12,14));
    exterior.addPath(foot);
    p.save();p.setClipPath(exterior,Qt::IntersectClip);
    for(int i=10;i>0;--i){
        const double width=i*.58;
        p.setBrush(QColor(60,36,14,4+(10-i)*2));p.setPen(Qt::NoPen);
        p.drawRoundedRect(r.adjusted(1.7-width,3.3-width,1.7+width,3.3+width),rad+width,rad+width);
    }
    p.restore();
    p.setBrush(Qt::NoBrush);
    const auto white=QColor(255,255,251,249);
    const auto edge=gradient(r.topLeft(),r.bottomRight(),{
        {0,QColor(255,254,241,207)},{.22,QColor(223,190,155,183)},
        {.51,QColor(255,230,200,206)},{.79,QColor(237,192,139,208)},{1,QColor(254,239,202,236)}});
    p.fillPath(foot.subtracted(inner),edge);
    p.setPen(QPen(QColor(149,102,68,152),.85*size));p.drawPath(foot);
    p.setPen(QPen(QColor(255,252,224,249),1.9*size));p.drawPath(contour(.95));
    p.setPen(QPen(QColor(155,104,63,70),1.0*size));p.drawPath(contour(2.4));
    p.fillPath(lip.subtracted(inner),gradient(r.topLeft(),r.bottomLeft(),{
        {0,QColor(255,244,226,215)},{.17,QColor(251,222,183,165)},{.64,QColor(252,226,198,188)},
        {.965,QColor(255,218,167,159)},{1,QColor(255,254,232,251)}}));
    p.setPen(QPen(white,1.6*size));p.drawPath(lip);
    p.setPen(QPen(gradient(r.topLeft(),r.bottomRight(),{
        {0,white},{.19,QColor(255,255,249,68)},{.52,QColor(255,239,219,119)},
        {.90,QColor(255,251,228,126)},{1,white}}),3.4*size));
    p.drawPath(contour(4.5,5.8));
    p.setPen(QPen(QColor(192,135,84,56),1.3*size));p.drawPath(contour(7.5,5.5));
    p.setPen(QPen(QColor(255,253,244,216),1.75*size));p.drawPath(contour(9.1,5.5));
    p.fillPath(inner,gradient(r.topLeft(),r.bottomRight(),{
        {0,QColor(255,239,215,245)},{.45,QColor(249,224,197,245)},
        {.85,QColor(244,213,181,247)},{1,QColor(253,227,193,246)}}));
    p.save();p.setClipPath(inner,Qt::IntersectClip);
    const auto box=inner.boundingRect();
    const auto fade=std::min({24.*size,box.width()*.22,box.height()*.22});
    for(QPointF axis:{QPointF(fade,0),QPointF(0,fade)}){
        p.fillRect(box,gradient(box.topLeft(),box.topLeft()+axis,{
            {0,QColor(140,91,44,89)},{.24,QColor(171,112,63,58)},{1,QColor(223,155,99,0)}}));
        p.fillRect(box,gradient(box.bottomRight(),box.bottomRight()-axis,{
            {0,QColor(255,255,252,207)},{.26,QColor(255,250,234,100)},{1,QColor(255,241,215,0)}}));
    }
    QRadialGradient diffuse(r.topLeft()+QPointF(r.width()*.27,r.height()*.23),r.width()*.55);
    diffuse.setStops({{0,QColor(255,252,238,46)},{1,QColor(255,246,220,0)}});
    p.fillRect(box,diffuse);
    p.restore();
    p.setPen(QPen(gradient(r.topLeft(),r.bottomRight(),{
        {0,QColor(220,162,108,160)},{.56,QColor(255,241,217,125)},{1,white}}),1.6*size));
    p.drawPath(inner);
    for(const auto& c:{r.topLeft(),r.bottomRight(),r.bottomLeft(),r.topRight()}){
        const bool hot=c==r.topLeft()||c==r.bottomRight();
        QRadialGradient glint(c,rad*1.95);
        glint.setStops({{0,QColor(255,255,255,hot?248:158)},
                         {.43,QColor(255,255,255,hot?218:76)},{1,QColor(255,248,226,0)}});
        p.setPen(QPen(glint,5.25*size));p.drawPath(contour(6.2,5.8));
    }
    // Two long softbox reflections skim the polished rim.
    p.setPen(QPen(gradient(r.bottomLeft(),r.bottomRight(),{
        {0,QColor(255,254,247,62)},{.09,white},{.26,QColor(255,254,247,147)},
        {.50,QColor(255,255,227,35)},{.74,QColor(255,255,227,88)},{.91,white},{1,QColor(255,255,253,95)}}),
        2.25*size,Qt::SolidLine,Qt::RoundCap));
    p.drawPath(contour(3.4,5.9));
    p.restore();
}

inline void peg(QPainter& p) {
    // Clear acrylic pin. It casts a soft amber shadow and focuses a small
    // patch of light beyond the lower bevel.
    QRadialGradient shadow(14,18,35);
    shadow.setStops({{0,QColor(155,84,26,84)},{.38,QColor(182,110,57,59)},
                     {.77,QColor(195,134,74,25)},{1,QColor(204,140,69,0)}});
    disk(p,14,18,35,shadow);
    disk(p,3,5,17.2,gradient({-14,-8},{11,14},{{0,QColor(206,152,108,101)},
             {.62,QColor(147,77,21,63)},{1,QColor(255,254,243,238)}}));
    QRadialGradient top(-8,-10,27);
    top.setStops({{0,QColor(255,255,255,250)},{.23,QColor(255,255,251,235)},
        {.44,QColor(255,240,206,167)},{.72,QColor(206,147,92,84)},{1,QColor(255,251,222,189)}});
    disk(p,0,0,16,top);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255,255,255,233),4.4,Qt::SolidLine,Qt::RoundCap));
    p.drawArc(QRectF(-14,-14,28,28),77*16,84*16);
    disk(p,-6,-8,6.2,Qt::white);
    disk(p,7,9,4.5,QColor(255,254,247,235));
    disk(p,9,13,2.4,QColor(255,245,223,223));
}

// Cobalt against the warm plate stays legible even when adjacent colour
// swatches are both almost white. The plus sign also works without hue.
inline QColor guideInk(){return QColor("#06577d");}
inline void target(QPainter& p,QColor col,bool selected) {
    if(selected){
        disk(p,0,0,45.5,guideInk());
        disk(p,0,0,36,QColor("#fcffff"));
        disk(p,0,0,29,col);
        p.setPen(QPen(qGray(col.rgb())>=140?guideInk():QColor("#ffffff"),
                      8.5,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(QPointF(-13,0),QPointF(13,0));
        p.drawLine(QPointF(0,-13),QPointF(0,13));
        return;
    }
    const int level=qGray(col.rgb());
    const bool ivory=level>221&&col.saturation()<38;
    const double radius=ivory?20.:level<100?35.5:29.;
    const auto ink=ivory?mix(col,QColor(108,72,65),.45):col;
    const int amount=ivory?91:level<100?99:133;
    disk(p,1.2,1.7,radius,QColor(255,252,244,ivory?98:56));
    disk(p,0,0,radius,gradient({-radius*.5,-radius},{radius*.5,radius},
        {{0,alpha(mix(ink,QColor(114,62,31),.18),amount+16)},
         {.35,alpha(ink,amount)},{1,alpha(ink,amount-11)}}));
}

inline void grip(QPainter &p,QPointF outside,QPoint corner,bool hot){
    p.save();
    p.translate(outside);
    p.scale(-corner.x(),-corner.y());
    for(int k=0;k<3;k++){
        const double d=4.8+k*3.9;
        const QPointF a(14,d),b(d,14);
        p.setPen(QPen(QColor(255,254,241,238),2.8,Qt::SolidLine,Qt::RoundCap));
        p.drawLine(a+QPointF(.65,.65),b+QPointF(.65,.65));
        p.setPen(QPen(hot?QColor("#973b14"):QColor(142,75,31,150),hot?2.4:1.8,
                      Qt::SolidLine,Qt::RoundCap));
        p.drawLine(a,b);
    }
    p.restore();
}

// A rounded annulus viewed almost end-on. The front lip, extruded side
// wall and recessed bore have different normals. Solve their lighting once
// for each size and temperature, then tint that field for every bead colour.
// All dimensions here are in units of one grid pitch.
struct Reflection {
    float diffuse=0,specular=0,warm=0,backlight=0;
    quint8 bridge=0;
    bool visible=false;
};
inline const QVector<Reflection>& surface(int size,int hot,bool open,int variation){
    static thread_local QCache<int,QVector<Reflection>> fields(4096);
    const int key=size*64+hot*8+int(open)*4+variation;
    if(auto *src=fields.object(key))return *src;
    auto *field=new QVector<Reflection>(size*size);
    const double heat=hot*.25;
    const double outer=.489+.005*heat,inner=.214-.142*heat;
    const double thickness=.075-.063*heat;
    const double axis=.944+.05*heat;
    // Small differences in the bevel redirect the catchlight, while the
    // physical outside diameter and exact centre stay locked to the peg.
    const double turn=variation==0?0.:variation==1?.125:-.115;
    const double lx=std::sin(.715+turn),ly=std::cos(.715+turn);
    const auto sq=[](double x){return x*x;};
    const auto gaussian=[&](double x){return std::exp(-.5*sq(x));};
    for(int iy=0;iy<size;iy++)for(int ix=0;ix<size;ix++){
        auto &pixel=(*field)[iy*size+ix];
        const double x=(ix+.5)/size-.5,y=(iy+.5)/size-.5;
        const double v=(y+thickness*.47)/axis;
        const double r=std::sqrt(x*x+v*v);
        const double axial=(-lx*x-ly*v)/std::max(.00001,r);
        double diffuse=0,specular=0,warm=0;
        if(r>outer){
            // A short extrusion remains visible underneath the near edge.
            const double bottom=std::sqrt(std::max(0.,outer*outer-x*x))*axis;
            if(std::abs(x)<=outer&&y>0&&y<bottom+thickness*.53){
                const double depth=(y+thickness*.47-bottom)/thickness;
                diffuse=.735-.19*depth-.135*(x/outer)+.08*gaussian((x+.31)/.13);
                warm=.62;
                specular=.23*gaussian((x+.30)/.037)+.095*gaussian((x-.34)/.036);
            }else{
                // Only an actual fused neighbour connects across a cell boundary.
                if(std::abs(y)<heat*.23)pixel.bridge=x<0?4:1;
                else if(std::abs(x)<heat*.23)pixel.bridge=y<0?8:2;
                else continue;
                diffuse=.74+.16*axial;
                warm=.22;
            }
        }else if(r<inner){
            const double depth=r/inner;
            const double aperture=std::hypot(x-.008*(1-heat),(y-.020*(1-heat))/axis)/inner;
            if(open&&aperture<.68)continue;
            // Shadow cast by the near lip and warm light bounced from the plate.
            diffuse=.195+.17*(1-axial)+.10*(1-depth);
            warm=.86;
            if(aperture<.65){
                diffuse=.285+.12*aperture+.072*(1-axial);
                warm=.89;
                pixel.backlight=float(gaussian((x-.015)/.077)*gaussian((y-.059)/.059));
            }
            specular+=.27*gaussian((depth-.93)/.088)*std::max(0.,-axial);
        }else{
            const double t=2*(r-inner)/(outer-inner)-1;
            const double edge=std::abs(t);
            const double radial=t*(.16+.76*edge*edge*edge);
            const double nz=std::sqrt(1.-radial*radial);
            const double light=std::max(0.,.66*nz+.751*axial*radial);
            // Blinn half-vector of an upper-left softbox and its thin diffuser.
            const double half=std::clamp(.911*nz+.412*axial*radial,0.,1.);
            const double keyLight=std::max(0.,axial),fillLight=std::max(0.,-axial);
            diffuse=.695+.45*light+.142*axial-.086*std::pow(edge,5);
            warm=.56*(1-light)+.025;
            const double broad=std::pow(half,23);
            const double sheen=std::pow(half,170);
            const double arc=std::pow(keyLight,2.5)*gaussian((t-.715)/.15);
            const double innerRim=std::pow(fillLight,2)*gaussian((t+.76)/.145);
            const double glint=gaussian((x+.326+turn*.19)/.052)*gaussian((v+.272-turn*.26)/.045);
            const double reflected=std::pow(fillLight,4)*gaussian((t-.725)/.135);
            specular=.175*broad+.30*sheen+.83*arc+.47*innerRim+.63*glint+.36*reflected;
        }
        pixel.diffuse=float(diffuse);
        pixel.specular=float(std::min(.97,specular));
        pixel.warm=float(warm);
        pixel.visible=true;
    }
    fields.insert(key,field,1+int(field->size()*sizeof(Reflection)/1024));
    return *field;
}
// Bits 0..3 encode R, D, L, U. Bits 4..7 specify filled corners DR,
// DL, UL, UR. A diagonal alone never welds two isolated pieces together.
inline int bondedEdges(int mask){
    const int sides=mask&15;
    return sides|(mask&((sides&((sides>>1)|(sides<<3)))<<4)&0xf0);
}

// Pressing spreads the rim out into the gaps. The surface normal flattens
// across joined edges; only edges exposed to air get a raised, polished bevel.
// A single form is shared by every pigment with the same neighbourhood.
struct PressLight {
    float diffuse,sheen;
};
inline const QVector<PressLight>& pressForm(int size,int hot,int sides,int variation){
    static thread_local QCache<int,QVector<PressLight>> forms(4096);
    const int key=(size<<13)|(hot<<10)|(sides<<2)|variation;
    if(const auto *form=forms.object(key))return *form;
    auto *form=new QVector<PressLight>(size*size);
    const float f=hot*.25f;
    const float radius=.50f-.27f*f;
    const float joint=.48f*(1.f-f);
    const float bevel=.095f+.035f*f;
    const float turn=variation==1?1.f:variation==2?-1.f:0.f;
    const float tilt=variation==1?.15f:variation==2?1.05f:.68f;
    for(int iy=0;iy<size;++iy)for(int ix=0;ix<size;++ix){
        auto &pixel=(*form)[iy*size+ix];
        const float x=(ix+.5f)/size-.5f,y=(iy+.5f)/size-.5f;
        const float dx=.5f-std::abs(x),dy=.5f-std::abs(y);
        const bool joinX=sides&(x<0?4:1),joinY=sides&(y<0?8:2);
        const bool corner=sides&(y<0?(x<0?64:128):(x<0?32:16));
        const float r=(joinX||joinY)?joint:radius;
        // Signed distance in one quadrant. A solid 2 x 2 block has no
        // central pinhole. A missing diagonal leaves a tiny concave cuff.
        float d=1.f,nx=0.f,ny=0.f;
        if(dx<r&&dy<r){
            const float a=r-dx,b=r-dy,len=std::sqrt(a*a+b*b);
            d=r-len;nx=a/len;ny=b/len;
        }else if(joinX&&joinY&&!corner&&dx<.16f&&dy<.16f){
            const auto len=std::sqrt(dx*dx+dy*dy);
            d=len-.071f;nx=dx/len;ny=dy/len;
        }else if(!joinX&&(joinY||dx<dy)){
            d=dx;nx=1.f;
        }else if(!joinY){
            d=dy;ny=1.f;
        }
        if(d<0){
            pixel={0,0};
            continue;
        }
        const float facing=nx*(x<0?.63f:-.63f)+ny*(y<0?.777f:-.777f);
        const float rim=std::max(0.f,1.f-d/bevel);
        const float shine=std::max(0.f,1.f-std::abs(rim-.46f)*2.1f);
        // The former bore is now a shallow pressed depression. Its profile
        // and broad reflection vanish smoothly into an adjoining flat sheet.
        const float u=x+.024f*turn,v=y-.017f*turn;
        const float radial=u*u*(1+turn*.16f)+v*v*(1-turn*.14f);
        const float dent=std::max(0.f,1.f-radial*20.f);
        const float lip=std::max(0.f,1.f-std::abs(radial-.036f)*33.f);
        const float soften=(1.f-4.f*x*x)*(1.f-4.f*y*y);
        quint32 grain=quint32(iy*size+ix+variation*101)*0x9e3779b9u;
        grain=(grain^(grain>>16))*0x7feb352du;
        const float texture=(int(grain>>24)-128)*.00016f;
        const float pressure=.041f*dent*dent+.091f*lip*(-u-v);
        const float band=std::max(0.f,1.f-std::abs(tilt*x+y+.265f+.095f*turn)*3.35f);
        // The broad satin highlight fades to the same value on both sides
        // of a weld. Only the exposed perimeter shows a darker side wall.
        pixel.diffuse=.979f+texture-pressure-.088f*(x+y)*soften
                      -rim*rim*(.31f-.205f*facing);
        pixel.sheen=.011f+(.022f+.058f*band*band)*soften+std::max(0.f,u+v)*lip*.17f
                    +shine*shine*(.165f+.545f*std::max(0.f,facing));
    }
    forms.insert(key,form,1+int(form->size()*sizeof(PressLight)/1024));
    return *form;
}
inline QImage pressedPlastic(int unit,QColor color,int hot,int neighbours,int variation) {
    const int size=std::clamp(unit*2,28,160);
    const auto *form=pressForm(size,hot,bondedEdges(neighbours),variation).constData();
    QImage dst(size,size,QImage::Format_ARGB32_Premultiplied);
    const auto gray=qGray(color.rgb());
    const float red=color.red()*1.055f-gray*.055f,green=color.green()*1.055f-gray*.055f,
                blue=color.blue()*1.055f-gray*.055f;
    for(int y=0;y<size;y++){
        auto *row=reinterpret_cast<QRgb*>(dst.scanLine(y));
        for(int x=0;x<size;x++){
            const auto &p=form[y*size+x];
            if(p.diffuse==0){row[x]=0;continue;}
            const auto channel=[&](float c){
                const float base=p.diffuse*c;
                return std::clamp(int(base+(255.f-base)*p.sheen+.5f),0,255);
            };
            row[x]=qRgb(channel(red),channel(green),channel(blue));
        }
    }
    return dst.scaled(unit,unit,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
}
inline QImage plastic(int unit,QColor color,int hot,int neighbours,bool open,int variation=0,bool paper=false){
    if(hot>=4)return pressedPlastic(unit,color,4,neighbours,variation);
    const int size=std::clamp(unit*2,52,192);
    const auto* normals=surface(size,hot,open,variation).constData();
    QImage result(size,size,QImage::Format_ARGB32_Premultiplied);
    const float gray=qGray(color.rgb());
    const float pale=std::clamp((gray-157.f)/98.f,0.f,1.f);
    // Neutral paper reflects light back through pale beads. The amber
    // bounce from the pegboard would otherwise turn pale blue into ochre.
    const float key=paper?.52f+.35f*pale:1.f;
    const float transmission=std::clamp((88.f-gray)/29.f,0.f,1.f)*
                             std::clamp((gray-22.f)/30.f,0.f,1.f);
    // The chromatic absorption of a thick wall differs from a flat swatch.
    const float cr=color.red()*1.16f-gray*.16f;
    const float cg=color.green()*1.16f-gray*.16f;
    const float cb=color.blue()*1.16f-gray*.16f;
    for(int i=0;i<size;++i){
        auto* out=reinterpret_cast<QRgb*>(result.scanLine(i));
        for(int j=0;j<size;++j){
            const auto &p=normals[i*size+j];
            if(!p.visible||(p.bridge&&!(neighbours&p.bridge))){out[j]=0;continue;}
            const auto rgb=[&](float c,float tint,float bounce){
                const float base=paper?c*(p.diffuse+.025f)+p.warm*pale*91.f:
                    c*p.diffuse+p.warm*tint+p.backlight*transmission*bounce;
                return std::clamp(int(base+(255.f-base)*p.specular*key+.5f),0,255);
            };
            out[j]=qRgb(rgb(cr,112*pale,186),rgb(cg,41*pale-9,136),rgb(cb,-33*pale-16,87));
        }
    }
    auto ring=result.scaled(unit,unit,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    if(!hot)return ring;
    auto pressed=pressedPlastic(unit,color,hot,neighbours,variation);
    QPainter p(&pressed);
    p.setOpacity(hot==1?.78:hot==2?.48:.19);
    p.drawImage(QPoint(),ring);
    p.end();
    return pressed;
}
// Also used by the moving tool and colour legend. Render at a constant
// optical resolution to avoid rebuilding a sprite during cursor motion.
inline void bead(QPainter& p,QColor col,double heat=0,int neighbours=0,bool clear=false){
    static thread_local QCache<quint64,QImage> cache(2048);
    const int hot=std::clamp(qRound(heat*4),0,4);
    const auto key=(quint64((hot<<9)|(bondedEdges(neighbours)<<1)|clear)<<32)|col.rgba();
    auto *sprite=cache.object(key);
    if(!sprite){
        sprite=new QImage(plastic(72,col,hot,neighbours,clear));
        cache.insert(key,sprite,1+int(sprite->sizeInBytes()/1024));
    }
    p.save();p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRectF(-50,-50,100,100),*sprite);
    p.restore();
}

inline int neighbours(const QByteArray& placed,int i,int w){
    const bool r=i%w<w-1,d=i+w<placed.size(),l=i%w!=0,u=i>=w;
    return (r&&placed.at(i+1)?1:0)|(d&&placed.at(i+w)?2:0)|
           (l&&placed.at(i-1)?4:0)|(u&&placed.at(i-w)?8:0)|
           (d&&r&&placed.at(i+w+1)?16:0)|(d&&l&&placed.at(i+w-1)?32:0)|
           (u&&l&&placed.at(i-w-1)?64:0)|(u&&r&&placed.at(i-w+1)?128:0);
}

inline QColor field(QColor col) {
    return mix(QColor(250,223,185),col,qGray(col.rgb())>201?.60:.37);
}

// One shared sprite per colour/material. Cache contains premultiplied pixels only.
class Atlas {
    QCache<quint64,QImage> cache{5*1024};
public:
    void clear(){cache.clear();}
    const QImage& image(int unit,int index,QColor col,bool placed,bool selected,int hot=0,int sides=0,
                        bool clearHole=false,bool dim=false,int indexInGrid=0,bool paper=false) {
        const bool vary=placed&&unit>=16&&(!hot||(hot==4&&sides==255));
        const int variation=vary?(quint32(indexInGrid)*2654435761u>>19)%3:0;
        // Eight neighbour flags occupy bits 6..13. RGB is already present
        // in the lower word, so only the distinction peg/target is needed.
        const quint64 variant=(index!=0)|(placed<<1)|(selected<<2)|(hot<<3)|
                              (bondedEdges(sides)<<6)|(clearHole<<14)|(unit<<15)|
                              (dim<<23)|(variation<<24)|(paper<<26);
        const auto id=(variant<<32)|col.rgba();
        if (auto* b=cache.object(id))return *b;
        if(placed){
            auto *img=new QImage(plastic(unit,col,hot,sides,clearHole,variation,paper));
            cache.insert(id,img,1+int(img->sizeInBytes()/1024));
            return *img;
        }
        const int sample=unit<24?unit*2:unit;
        QImage tmp(sample,sample,QImage::Format_ARGB32_Premultiplied);
        tmp.fill(Qt::transparent);
        QPainter q(&tmp);q.setRenderHint(QPainter::Antialiasing);
        q.translate(sample*.5,sample*.5);q.scale(sample*.01,sample*.01);
        if(index){
            if(dim)q.setOpacity(.43);
            if(selected&&unit<8)disk(q,0,0,43,guideInk());
            else target(q,col,selected);
        }
        else {q.setOpacity(.82);peg(q);}
        q.end();
        auto *img=new QImage(sample==unit?tmp:tmp.scaled(unit,unit,Qt::IgnoreAspectRatio,Qt::SmoothTransformation));
        cache.insert(id,img,1+int(img->sizeInBytes()/1024));
        return *img;
    }
};
} // namespace BeadArt
