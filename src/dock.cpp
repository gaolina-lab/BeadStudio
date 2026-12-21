#include "dock.h"
#include "dock_art.h"
#include "board_art.h"
#include <cmath>
#include <optional>

namespace {

enum class Kind { Handle, NewWork, Bin, ToolBox, Album, Pin, Settings, Finish };
enum Side { Left, Right, Top, Bottom };

using namespace DockArt;

// A moulded ivory key has a bright top bevel and a darker lower wall. Its
// stamp is inset rather than painted over the reflections.
void paintButton(QPainter& p,const QRectF& r,bool hot,bool special,bool primary=false){
    const double d=std::min(r.width(),r.height()),corner=primary?d*.5:d*.31;
    auto wall=ramp(r.topLeft(),r.bottomLeft(),{{0,QColor("#fffaf0")},{.82,QColor("#fff3db")},
        {.95,QColor("#deaf78")},{1,QColor("#aa7748")}});
    rounded(p,r,corner,wall);
    const auto face=r.adjusted(.55,.3,-1,-d*.055);
    auto glaze=ramp(face.topLeft(),face.bottomRight(),{{0,QColor("#fffef6")},
        {.18,QColor(hot?"#fffef4":"#fff0d9")},{.68,QColor(special?"#ffcf8b":"#ffe4bf")},
        {.91,QColor("#f9dbab")},{1,QColor("#fff8e7")}});
    rounded(p,face,corner,glaze);
    auto bevel=ramp(face.topLeft(),face.bottomRight(),{{0,Qt::white},{.45,QColor(255,254,245,186)},
        {.71,QColor(254,237,212,90)},{1,QColor(179,120,62,122)}});
    edge(p,face.adjusted(.8,.8,-.8,-.8),std::max(2.,corner-1.3),bevel,d*.047);
    edge(p,r,corner,QColor(130,80,27,64),.8);
}

void glyph(QPainter &p,Kind kind,QPointF pos,bool pen,double scale,bool hot,bool pinned=false){
    p.save();p.translate(pos);p.scale(scale,scale);
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    if(kind==Kind::NewWork){
        path.addRoundedRect(QRectF(-2.,-9,4,18),1.8,1.8);
        path.addRoundedRect(QRectF(-9,-2,18,4),1.8,1.8);
    }else if(kind==Kind::Album){
        path.setFillRule(Qt::OddEvenFill);
        path.addRoundedRect(QRectF(-10,-9,20,18),2.2,2.2);
        path.addRoundedRect(QRectF(-7.6,-6.6,15.2,13.2),.8,.8);
        path.addEllipse(QPointF(-3.5,-3.),1.65,1.65);
        path.addPolygon(QPolygonF{{-7.65,5.8},{-3.8,1.1},{-.8,3.9},{3.6,-1.4},{7.65,3.7},{7.65,6.6},{-7.65,6.6}});
    }else if(kind==Kind::ToolBox){
        p.rotate(42);
        if(pen){
            path.addRoundedRect(QRectF(-3.2,-11,6.4,15.1),2,2);
            path.addRoundedRect(QRectF(-4.4,-2,8.8,2.5),1,1);
            path.moveTo(-2.5,4);path.lineTo(2.5,4);path.lineTo(0,10.6);path.closeSubpath();
        }else{
            path.addRoundedRect(QRectF(-3.4,-11.5,6.8,8.5),3.4,3.4);
            path.addRoundedRect(QRectF(-5.6,-5.8,11.2,2.6),1.2,1.2);
            path.moveTo(-3.,-3.4);path.lineTo(-3.,6.4);path.lineTo(-1.1,9.8);
            path.quadTo(0.,12.,1.1,9.8);path.lineTo(3,6.4);path.lineTo(3,-3.4);path.closeSubpath();
            QPainterPath slot;slot.addRoundedRect(QRectF(-1.3,-3.2,2.6,9.9),1.2,1.2);
            path=path.subtracted(slot);
        }
    }else if(kind==Kind::Pin){
        // An upright pin and the inset finish distinguish the two states
        // even without colour. The pointed stem stays visible at small sizes.
        if(!pinned)p.rotate(37);
        path.addRoundedRect(QRectF(-6.5,-10.5,13,3.9),1.8,1.8);
        path.moveTo(-4.3,-7.6);path.lineTo(-5.1,-1.7);
        path.quadTo(-8.5,.4,-8.5,2.9);path.lineTo(8.5,2.9);
        path.quadTo(8.5,.4,5.1,-1.7);path.lineTo(4.3,-7.6);
        path.closeSubpath();
        path.addPolygon(QPolygonF{{-1.35,2.8},{-1.1,9.3},{0,12.2},{1.1,9.3},{1.35,2.8}});
        if(pinned){
            p.fillPath(path.translated(0,.9),QColor("#24544c"));
            p.fillPath(path,QColor("#fff9e8"));
            p.restore();return;
        }
    }else if(kind==Kind::Settings){
        path.addEllipse(QPointF(),8.7,8.7);
        QPainterPath lug;lug.addRoundedRect(QRectF(-1.77,-10.8,3.54,4.7),1.15,1.15);
        for(int i=0;i<10;++i)path=path.united(QTransform().rotate(36*i).map(lug));
        QPainterPath ring;ring.addEllipse(QPointF(),3.85,3.85);
        path=path.subtracted(ring);
    }
    p.fillPath(path.translated(0,.85),QColor(255,255,244,242));
    p.fillPath(path.translated(0,-.55),QColor("#935c2f"));
    auto gold=ramp({-6,-9},{6,10},{{0,QColor("#b67a3f")},{.46,QColor(hot?"#ba6a2b":"#d7a369")},{1,QColor("#a56933")}});
    p.fillPath(path,gold);
    p.restore();
}

QString stageName(Stage stage) {
    switch(stage){
    case Stage::Covering:return QStringLiteral("覆纸");
    case Stage::Heating:return QStringLiteral("熨烫");
    case Stage::Peeling:return QStringLiteral("揭纸");
    case Stage::Lifting:return QStringLiteral("取下");
    default:return QStringLiteral("完成");
    }
}

class Chip : public QAbstractButton {
public:
    Chip(Kind type,QWidget *p) : QAbstractButton(p), kind(type) {
        setCursor(kind==Kind::Handle?Qt::OpenHandCursor:Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_Hover);
        setAutoRepeat(false);
    }
    Kind kind;
    int colorId=0;
    QColor color;
    bool selected=false, pen=false, folded=false, flash=false, drag=false;
    bool keyboardFocus=false;
    QString label;
    int held=0;
    QPixmap image;
    QVariantAnimation press;
    bool rotatedTray() const {return !folded&&width()<height();}
    double trayScale() const {
        return std::min(std::max(width(),height())/170.,std::min(width(),height())/119.);
    }
    QRectF face() const{
        const auto center=QRectF(rect()).center();
        if(kind==Kind::Bin||folded){
            const double k=trayScale();
            if(rotatedTray())return QRectF(center.x()-55*k,center.y()-75*k,111*k,150*k);
            return QRectF(center.x()-75*k,center.y()-56*k,150*k,111*k);
        }
        const double s=std::min(width(),height())*.855;
        return QRectF(center.x()-s/2-1,center.y()-s/2-1.5,s,s);
    }
    void take(bool usingPen){
        pen=usingPen;
        if(qApp->property("beadReducedMotion").toBool())return;
        if(press.startValue().isNull()){
            press.setStartValue(0.);press.setKeyValueAt(.25,1.);
            press.setKeyValueAt(.68,0.);press.setEndValue(0.);
            connect(&press,&QVariantAnimation::valueChanged,this,[this]{update();});
        }
        press.stop();press.setDuration(pen?145:230);press.start();
    }
    void describe(const QString &s){
        setAccessibleName(s);
        setToolTip(s);
        setToolTipDuration(2100);
    }
    void focusInEvent(QFocusEvent *e) override {
        keyboardFocus=(e->reason()==Qt::TabFocusReason || e->reason()==Qt::BacktabFocusReason);
        QAbstractButton::focusInEvent(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const QRectF box(rect());
        QPointF center=box.center();
        const bool hot=underMouse()||flash;
        const double push=press.state()==QAbstractAnimation::Running?press.currentValue().toDouble():0;
        p.translate(0,std::max(isDown()?1.35:0.,push*2.1));
        if(kind==Kind::Bin || folded){
            const qreal dpi=std::max<qreal>(1.6,devicePixelRatioF());
            if(image.isNull()||image.devicePixelRatioF()!=dpi){
                image=QPixmap(QSize(qRound(170*dpi),qRound(132*dpi)));
                image.setDevicePixelRatio(dpi);image.fill(Qt::transparent);
                QPainter q(&image);
                paintBin(q,QRectF(9,5,150,111),folded?QColor("#efbe9f"):color,folded,false);
            }
            p.translate(center);
            if(rotatedTray())p.rotate(90);
            const double factor=trayScale()*((hot?1.022:1.)-push*.045);
            p.scale(factor,factor);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap(QPointF(-84,-61),image);
            if(kind==Kind::Bin&&selected&&!pen&&press.state()==QAbstractAnimation::Running){
                const double u=double(press.currentTime())/press.duration();
                const double lift=std::clamp((u-.22)/.78,0.,1.);
                p.save();
                p.setOpacity(std::clamp((1.-u)*3.,0.,1.));
                p.translate(17+7*lift,3-34*lift*lift);
                looseBead(p,{},color,15.5+2*lift,.44-.38*lift,32-27*lift);
                p.rotate(-48.);
                const double gap=15.+6.*std::max(0.,1.-u*4.)+2.*lift;
                for(int side:{-1,1}){
                    const QLineF prong({0,side*gap},{58,side*8.});
                    p.setPen(QPen(QColor(69,58,54,218),6.2,Qt::SolidLine,Qt::RoundCap));p.drawLine(prong);
                    p.setPen(QPen(QColor("#fffcf2"),3.6,Qt::SolidLine,Qt::RoundCap));p.drawLine(prong);
                }
                p.restore();
            }
            if(selected||hot){
                edge(p,QRectF(-76,-57,152,113),27,selected?QColor("#995427"):QColor(255,255,255,194),2.6);
                edge(p,QRectF(-73,-54,146,107),24,QColor("#fffbdf"),2.);
            }
            if(selected){
                const auto radius=std::clamp(8./factor,10.,18.);
                p.translate(-65.+radius*.35,44.-radius*.32);
                p.scale(radius/10,radius/10);
                p.setPen(QPen(QColor("#fff5ce"),1.7));
                p.setBrush(QColor("#8e481d"));p.drawEllipse(QPointF(),10.,10.);
                p.setPen(QPen(Qt::white,2.5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
                p.drawPolyline(QPolygonF{{-4.8,0},{-1.6,3.3},{5,-3.8}});
            }
        }else if(kind==Kind::Handle){
            p.translate(center);if(width()<height())p.rotate(90);
            const double factor=std::min(1.2,std::max(width(),height())/44.);
            p.scale(factor,factor);
            paintButton(p,QRectF(-18,-7.2,36,14.4),hot,drag);
            p.setPen(Qt::NoPen);p.setBrush(QColor(255,250,223,220));
            for(int x=-7;x<=7;x+=7)p.drawEllipse(QPointF(x,.35),1.6,1.6);
            p.setBrush(hot?QColor("#854621"):QColor("#ae764d"));
            for(int x=-7;x<=7;x+=7)p.drawEllipse(QPointF(x,-.5),1.55,1.55);
        }else{
            const QRectF r=face();
            const qreal s=r.width();
            paintButton(p,r,hot,kind==Kind::Finish||flash,kind==Kind::NewWork);
            if(kind==Kind::Finish){
                const auto inset=r.adjusted(1.7,1.5,-2.2,-2.8);
                rounded(p,inset,s*.26,ramp(inset.topLeft(),inset.bottomLeft(),{
                    {0,QColor("#699d8e")},{1,QColor(hot?"#194940":"#2d655a")}}));
                QFont f=font();f.setPixelSize(std::clamp(qRound(s*.33),11,16));f.setWeight(QFont::DemiBold);
                p.setFont(f);p.setPen(QColor("#fffef6"));p.drawText(inset,Qt::AlignCenter,label);
            }else{
                if(kind==Kind::Pin&&isChecked()){
                    const auto inset=r.adjusted(2.1,1.7,-2.75,-3.25);
                    rounded(p,inset,s*.25,ramp(inset.topLeft(),inset.bottomLeft(),{
                        {0,QColor("#28594f")},{.25,QColor("#40796c")},{1,QColor("#63a493")}}));
                    edge(p,inset,s*.25,QColor("#2d685d"),.9);
                }
                glyph(p,kind,r.center()-QPointF(0,s*.025),pen,s/36,hot,isChecked());
                if(kind==Kind::ToolBox&&held>0){
                    const QRectF badge(r.right()-13,r.bottom()-13,17,16);
                    rounded(p,badge,8,QColor("#84421d"));
                    QFont f=font();f.setPixelSize(10);f.setWeight(QFont::Bold);p.setFont(f);
                    p.setPen(QColor("#fff2d6"));p.drawText(badge,Qt::AlignCenter,QString::number(held));
                }
            }
        }
        if(hasFocus()&&keyboardFocus){
            p.resetTransform();p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#177568"),1.9));
            p.drawRoundedRect(box.adjusted(1,1,-1,-1),7,7);
        }
    }
};
} // namespace

QPixmap flowerIcon(int size) {
    if(size<=0)return {};
    // The seven-bead flower is built from the same mould as the board.
    const int resolution=std::max(144,size);
    QPixmap icon(resolution,resolution);icon.fill(Qt::transparent);
    QPainter p(&icon);p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.translate(.47*resolution,.445*resolution);
    p.scale(resolution/348.,resolution/348.);
    const QPointF offsets[]={{14,-96},{90,-36},{76,60},{-14,96},{-90,36},{-76,-60},{0,0}};
    for(auto at:offsets)
        p.drawImage(QRectF(at-QPointF(150,150),QSizeF(300,300)),BeadArt::castShadow(72));
    for(auto at:offsets){
        p.save();p.translate(at);
        BeadArt::bead(p,at.isNull()?QColor("#ffbe24"):QColor("#fff5da"));
        p.restore();
    }
    p.end();return icon.scaled(size,size,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
}


struct Dock::State {
    Dock *dock;
    Work *work=nullptr;
    Chip *handle,*add,*tool,*book,*pin,*gear,*next;
    QVector<Chip*> pool;
    int count=0, first=0, shown=0, delta=0;
    bool isSmall=false, moving=false;
    QImage shadows;
    Side shadowSide=Right;
    QPointer<QScreen> screen;
    Side side=Right;
    double ratio=.5;
    QPoint press;
    QTimer glowTimer;
    static constexpr int pitch=49, bar=64, border=4;

    Chip *make(Kind kind, const QString &help={}, std::function<void()> *handler=nullptr) {
        auto *b=new Chip(kind,dock);
        b->describe(help);
        b->installEventFilter(dock);
        if(handler)QObject::connect(b,&QAbstractButton::clicked,dock,[handler]{
            if(*handler)(*handler)();
        });
        return b;
    }
    void init(Dock *parent){
        dock=parent;
        handle=make(Kind::Handle);
        add=make(Kind::NewWork,"新建图纸 · 用自己的图片或模板",&dock->create);
        tool=make(Kind::ToolBox,"工具",&dock->tools);
        book=make(Kind::Album,"相册",&dock->album);
        pin=make(Kind::Pin);
        pin->setObjectName("pinWorkspace");
        pin->setCheckable(true);
        const auto describePin=[this](bool on){
            pin->describe(on?"取消置顶 · 底板和豆盒已固定到屏幕":
                             "固定到屏幕 · 底板和豆盒置顶，仍可拖动");
        };
        describePin(false);
        QObject::connect(pin,&QAbstractButton::toggled,dock,describePin);
        QObject::connect(pin,&QAbstractButton::clicked,dock,[this](bool on){
            if(dock->pinRequested)dock->pinRequested(on);
        });
        gear=make(Kind::Settings,"设置",&dock->settings);
        next=make(Kind::Finish,{},&dock->finish);
        glowTimer.setSingleShot(true);
        QObject::connect(&glowTimer,&QTimer::timeout,dock,[this]{tool->flash=false;tool->update();});
        QSettings s;
        side=Side(std::clamp(s.value("dock/edge",int(Right)).toInt(),0,3));
        ratio=std::clamp(s.value("dock/ratio",.5).toDouble(),0.,1.);
        const QString name=s.value("dock/screen").toString();
        screen=QGuiApplication::primaryScreen();
        for(auto *mon:QGuiApplication::screens()){
            watch(mon);
            if(mon->name()==name)screen=mon;
        }
        QObject::connect(qApp,&QGuiApplication::screenAdded,dock,[this](QScreen *mon){watch(mon);});
        QObject::connect(qApp,&QGuiApplication::screenRemoved,dock,[this](QScreen *mon){
            if(mon==screen||!screen){
                screen=QGuiApplication::primaryScreen();
                if(screen)reflow();
            }
        });
        QObject::connect(qApp,&QGuiApplication::applicationStateChanged,dock,[this](auto state){
            if(state!=Qt::ApplicationActive)cancel();
        });
    }
    void watch(QScreen *mon){
        QObject::connect(mon,&QScreen::availableGeometryChanged,dock,[this,mon]{
            if(screen==mon)reflow();
        });
    }
    void save(){
        QSettings s;
        s.setValue("dock/edge",int(side));
        s.setValue("dock/ratio",ratio);
        if(screen)s.setValue("dock/screen",screen->name());
    }
    bool vertical() const {return side==Left||side==Right;}
    QRect available() const {
        return (screen?screen.data():QGuiApplication::primaryScreen())->availableGeometry();
    }
    bool editing() const {return work&&work->stage==Stage::Editing;}
    bool hasStep() const {
        return work&&work->stage!=Stage::Finished&&(!editing()||work->full());
    }
    void updateTool(){
        const Tool t=work?work->tool:Tool{};
        tool->held=t.held;
        tool->pen=t.cap>1;
        tool->describe(tool->pen?QString("工具 · 拼豆笔 %1/%2 颗 · %3 连头").arg(t.held).arg(t.cap).arg(t.tip)
                              :QString("工具 · 镊子 %1/1 颗").arg(t.held));
        tool->update();
        for(int i=0;i<count;i++){
            auto *b=pool[i];
            const bool selected=t.color==b->colorId;
            if(b->selected!=selected){b->selected=selected;b->update();}
        }
    }
    // Use an integer number of slots; scrolling never displaces the other controls.
    void layout(std::optional<QPoint> pointer=std::nullopt){
        const QRect bounds=available().adjusted(border,border,-border,-border);
        const bool v=vertical(), step=hasStep();
        const int extent=v?bounds.height():bounds.width();
        // Keep the 32px grip and the original number of 49px colour slots.
        // Share spare space between the action keys, including the pin.
        const int actions=4+int(step);
        const int colorSlots=std::max(1,(extent-32-actions*46)/pitch);
        shown=isSmall||!editing()?0:std::min(count,colorSlots);
        const int unit=std::clamp((extent-32-shown*pitch)/(actions+1),32,46);
        const int fixed=32+(actions+1)*unit;
        first=std::clamp(first,0,std::max(0,count-shown));
        const int length=isSmall?bar:fixed+shown*pitch;
        const int room=std::max(0,extent-length);
        if(pointer&&room){
            const int x=v?pointer->y()-bounds.y():pointer->x()-bounds.x();
            ratio=std::clamp(double(x-(isSmall?bar/2:16))/room,0.,1.);
        }
        const int offset=qRound(room*ratio);
        const QPoint topLeft=v?QPoint(side==Left?bounds.left():bounds.right()-bar+1,bounds.y()+offset)
                              :QPoint(bounds.x()+offset,side==Top?bounds.top():bounds.bottom()-bar+1);
        const QRect dest(topLeft,v?QSize(bar,length):QSize(length,bar));
        if(dest.size()!=dock->size()||side!=shadowSide){
            shadows={};shadowSide=side;dock->update();
        }
        if(dest!=dock->geometry())dock->setGeometry(dest);
        int at=0;
        auto put=[&](Chip *b,int size,bool visible){
            if(visible){
                b->setGeometry(v?QRect(0,at,bar,size):QRect(at,0,size,bar));
                at+=size;
            }
            b->setVisible(visible);
        };
        handle->folded=isSmall;
        handle->describe(isSmall?"展开工作台 · 拖动停靠":"收起工作台 · 拖动停靠");
        put(handle,isSmall?bar:32,true);
        put(add,unit,!isSmall);
        for(int i=0;i<pool.size();++i)put(pool[i],pitch,i>=first&&i<first+shown);
        put(tool,unit,!isSmall);
        put(book,unit,!isSmall);
        put(pin,unit,!isSmall);
        put(gear,unit,!isSmall);
        put(next,unit,step&&!isSmall);
        if(step){
            next->label=stageName(work->stage);
            next->describe(editing()?"核对并完成作品":next->label+" · 查看操作提示或直接完成这一步");
            next->update();
        }
        handle->update();
    }
    void reflow(){
        cancel();
        layout();
        if(dock->areaChanged)dock->areaChanged();
    }
    void moveTo(QPoint p){
        if(auto *mon=QGuiApplication::screenAt(p))screen=mon;
        const QRect r=available();
        const int edges[]={p.x()-r.left(),r.right()-p.x(),p.y()-r.top(),r.bottom()-p.y()};
        const int nearest=int(std::min_element(edges,edges+4)-edges);
        if(edges[nearest]+8<edges[side])side=Side(nearest);
        layout(p);
    }
    void cancel(){
        moving=false;
        handle->drag=false;
        handle->setDown(false);
        handle->setCursor(Qt::OpenHandCursor);
    }
    void changed(){
        updateTool();
        if(dock->loaded)dock->loaded();
    }
    void giveBack(){
        if(editing()&&work->tool.held){
            work->tool.held=0;
            changed();
        }
    }
    void scroll(QWheelEvent *e){
        e->accept();
        if(!shown||count<=shown)return;
        auto axis=[](QPoint pt){return qAbs(pt.x())>qAbs(pt.y())?pt.x():pt.y();};
        delta+=e->pixelDelta().isNull()?axis(e->angleDelta()):axis(e->pixelDelta())*3;
        int step=delta/120;
        delta%=120;
        if(step){
            first=std::clamp(first-step,0,count-shown);
            layout();
        }
    }
    // A single press fills the barrel. Swapping colours is one operation,
    // so a full tool of a different colour still emits exactly one cue.
    void load(Chip *b){
        if(!editing())return;
        auto &t=work->tool;
        if(t.color==b->colorId&&t.held==t.cap)return;
        t.color=b->colorId;
        t.held=t.cap;
        b->take(t.cap>1);
        changed();
    }
};

Dock::Dock() : QWidget(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint),
               d(std::make_unique<State>()) {
    setAttribute(Qt::WA_TranslucentBackground);
#ifdef Q_OS_MACOS
    setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
    setWindowTitle("拼豆工具栏");
    d->init(this);
    bind(nullptr);
}
Dock::~Dock()=default;

void Dock::paintEvent(QPaintEvent*){
    // The trays share a cast shadow beneath the entire stack. Rendering it in
    // a child would cut it off at every button boundary. Geometry alone keys
    // this cache, so rolling the palette and hovering do not rebuild it.
    if(d->shadows.isNull()){
        auto& layer=d->shadows;
        layer=QImage(size(),QImage::Format_ARGB32_Premultiplied);
        layer.fill(Qt::transparent);
        for(auto child:findChildren<QAbstractButton*>(Qt::FindDirectChildrenOnly)){
            auto b=static_cast<Chip*>(child);
            if(b->isHidden()||(b->kind==Kind::Handle&&!b->folded))continue;
            const auto r=b->face().translated(b->pos());
            const auto extent=std::min(r.width(),r.height());
            const auto radius=extent*(b->kind==Kind::NewWork?.5:b->kind==Kind::Bin?.235:.31);
            const auto lift=std::clamp(extent*.104,3.,11.);
            const auto center=r.center()+QPointF(lift*.55,lift);
            const int span=qCeil(lift*2.5);
            const auto area=layer.rect().intersected(r.toAlignedRect().adjusted(-span,-span,span,span));
            for(int y=area.top();y<=area.bottom();++y){
                auto line=reinterpret_cast<QRgb*>(layer.scanLine(y));
                const double dy=std::abs(y+.5-center.y())-r.height()*.5+radius;
                for(int x=area.left();x<=area.right();++x){
                    const double dx=std::abs(x+.5-center.x())-r.width()*.5+radius;
                    const double sx=std::max(dx,0.),sy=std::max(dy,0.);
                    const double edge=std::sqrt(sx*sx+sy*sy)+std::min(0.,std::max(dx,dy))-radius;
                    const double u=std::clamp(.5-edge/(2.5*lift),0.,1.);
                    const double fade=std::min({1.,(x+.5)/8.,(y+.5)/8.,(width()-x-.5)/8.,(height()-y-.5)/8.});
                    const int alpha=qRound(144*u*u*(3-2*u)*fade);
                    if(alpha>qAlpha(line[x]))line[x]=qPremultiply(qRgba(33,33,23,alpha));
                }
            }
        }
    }
    QPainter painter(this);
    painter.drawImage(QPoint(),d->shadows);
}

void Dock::bind(Work *work){
    d->cancel();
    d->work=work;
    d->count=0;
    d->delta=d->first=0;
    if(work){
        auto &p=work->pattern;
        std::array<bool,65> used{};
        for(unsigned char id:p.target)if(id>0&&id<used.size())used[id]=true;
        Chip *prev=d->add;
        for(int id=1;id<int(used.size())&&id<p.palette.size();++id){
            if(!used[id])continue;
            if(d->count==d->pool.size())d->pool.append(d->make(Kind::Bin));
            auto *b=d->pool[d->count++];
            if(b->color!=p.palette[id]){b->image={};b->color=p.palette[id];}
            b->colorId=id;
            b->setObjectName("beadBin");
            b->describe(QString("%1  ·  %2   点击取豆\n镊子夹一颗，拼豆笔一次装满\n选色后按 N 定位同色空位").arg(id,2,10,QChar('0')).arg(b->color.name().toUpper()));
            b->update();
            setTabOrder(prev,b);
            prev=b;
        }
        setTabOrder(prev,d->tool);
    }
    refresh();
    for(int i=0;i<d->count;i++)if(d->pool[i]->selected&&i>=d->shown&&d->shown){
        d->first=i-d->shown+1;
        d->layout();
        break;
    }
}

void Dock::refresh(){
    d->updateTool();
    d->layout();
}

QRect Dock::area() const {
    QRect a=d->available();
    constexpr int reserve=State::bar+State::border*2;
    return a.adjusted(d->side==Left?reserve:0,d->side==Top?reserve:0,
                      d->side==Right?-reserve:0,d->side==Bottom?-reserve:0);
}

void Dock::collapse(bool small){
    if(d->isSmall==small)return;
    d->cancel();
    d->isSmall=small;
    refresh();
    if(folded)folded(small);
}
bool Dock::collapsed() const {return d->isSmall;}

void Dock::setPinned(bool pinned){
    d->pin->setChecked(pinned);
}

void Dock::glow(){
    d->tool->flash=true;
    d->tool->update();
    d->glowTimer.start(950);
}

void Dock::resetPosition(){
    d->screen=QGuiApplication::primaryScreen();
    d->side=Right;
    d->ratio=.5;
    d->save();
    d->reflow();
}

bool Dock::event(QEvent *e){
    if(d&&(e->type()==QEvent::WindowDeactivate||e->type()==QEvent::Hide))d->cancel();
    return QWidget::event(e);
}

bool Dock::eventFilter(QObject *obj,QEvent *event){
    // Installed only on our own buttons. Never listen to outside desktop input.
    auto *b=static_cast<Chip*>(obj);
    const bool handle=b==d->handle;
    const bool bin=b->kind==Kind::Bin;
    switch(event->type()){
    case QEvent::Wheel:
        if(bin){d->scroll(static_cast<QWheelEvent*>(event));return true;}
        break;
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseButtonPress:{
        auto *e=static_cast<QMouseEvent*>(event);
        if(e->button()==Qt::RightButton){d->giveBack();return true;}
        if(e->button()!=Qt::LeftButton)return false;
        if(handle){
            d->moving=false;
            d->press=e->globalPosition().toPoint();
            b->setDown(true);
            b->setCursor(Qt::ClosedHandCursor);
            return true;
        }
        if(bin){d->load(b);return true;}
        break;
    }
    case QEvent::MouseMove:{
        auto *e=static_cast<QMouseEvent*>(event);
        if(handle&&b->isDown()){
            QPoint p=e->globalPosition().toPoint();
            if((p-d->press).manhattanLength()>=QApplication::startDragDistance())d->moving=b->drag=true;
            if(d->moving)d->moveTo(p);
            return true;
        }
        break;
    }
    case QEvent::MouseButtonRelease:{
        auto *e=static_cast<QMouseEvent*>(event);
        if(e->button()!=Qt::LeftButton)break;
        if(bin)return true;
        if(handle&&b->isDown()){
            const bool moved=d->moving;
            d->cancel();
            if(moved){
                d->moveTo(e->globalPosition().toPoint());
                d->save();
                if(areaChanged)areaChanged();
            }else collapse(!collapsed());
            return true;
        }
        break;
    }
    case QEvent::KeyPress:{
        auto *e=static_cast<QKeyEvent*>(event);
        if(e->key()==Qt::Key_Space||e->key()==Qt::Key_Return||e->key()==Qt::Key_Enter){
            if(e->isAutoRepeat())return true;
            if(handle)collapse(!collapsed());
            else if(bin)d->load(b);
            else b->click();
            return true;
        }
        break;
    }
    default:break;
    }
    return QWidget::eventFilter(obj,event);
}

void Dock::mousePressEvent(QMouseEvent *e){
    if(e->button()==Qt::RightButton)d->giveBack();
    else QWidget::mousePressEvent(e);
}

void Dock::wheelEvent(QWheelEvent *e){
    e->accept();
    auto *b=childAt(e->position().toPoint());
    if(b&&d->pool.contains(static_cast<Chip*>(b)))d->scroll(e);
}
