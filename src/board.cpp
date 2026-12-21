#include "board.h"
#include "board_art.h"
#include "board_tools.h"
#include "board_finish.h"
#include <cmath>

namespace {
constexpr int Pad=25;
constexpr double MaxCell=64, Detail=8;
constexpr int Hot=220;
constexpr int SettleMs=150;
constexpr int MinFrame=180;
constexpr double AutoFraction=.68;
constexpr int SparseLimit=512;

QPoint direction(int d) {
    static const QPoint dirs[]={{1,0},{0,1},{-1,0},{0,-1}};
    return dirs[d&3];
}
int span(const Tool& t){return std::min(t.held,t.cap==1?1:std::min(8,t.tip));}
int indexOf(const Pattern& p,QPoint c) {
    if(c.x()<0||c.y()<0||c.x()>=p.w||c.y()>=p.h)return -1;
    return c.y()*p.w+c.x();
}
QPointF mid(const QRect& r){return r.topLeft()+QPointF(r.width()*.5,r.height()*.5);}
QSize fittedFrame(QSize available,const Pattern& p,double widthRatio,double heightRatio,double cap){
    const auto usable=[](int extent,double ratio){return std::max(1.,std::floor(extent*ratio)-2*Pad);};
    const double initial=std::min({cap,usable(available.width(),widthRatio)/p.w,
                                       usable(available.height(),heightRatio)/p.h});
    const auto side=[initial](int n){return std::max(MinFrame,2*Pad+qRound(n*initial));};
    return QSize(side(p.w),side(p.h)).boundedTo(available);
}
double ironRadius(const Pattern& p,double cell){
    return std::max(10./cell,std::clamp(std::min(p.w,p.h)*.13,1.5,48.));
}
int heatAt(const Work &w,int i) {
    if(w.stage>=Stage::Peeling)return 4;
    if(w.stage!=Stage::Heating || w.heat.size()<=i)return 0;
    const int value=quint8(w.heat[i]);
    return value>=Hot?4:std::min(3,(value+30)/60);
}
QRgb tinyPixel(const Work& w,int i,bool before=false){
    const auto& p=w.pattern;
    if(!p.target.at(i))return 0;
    if(const int c=w.placed.at(i)){
        auto color=p.palette.at(c);
        if(before||w.stage==Stage::Covering||(w.stage==Stage::Heating&&heatAt(w,i)<4))
            color=BeadArt::mix(color,QColor(216,194,172),.39);
        return color.rgb();
    }
    auto color=BeadArt::field(p.palette.at(p.target.at(i)));
    if(w.stage==Stage::Editing&&w.tool.color>0){
        if(w.tool.color==p.target.at(i))return BeadArt::guideInk().rgb();
        color=BeadArt::mix(color,QColor(253,229,196),.53);
    }
    return color.rgb();
}
}

struct Board::Cache {
    BeadArt::Atlas atlas;
    QCache<int,QImage> tiles{36*1024};
    QImage mini, plate;
    QVector<QPointF> tinyTargets;
    int unit=0,edge=16,selected=-1;
    QRectF pulse;
    QTimer timer,tweezerTimer,guide;
    QElapsedTimer watch,tweezerClock,guideClock;
    QByteArray fused;
    QVector<QPointF> misses;
    bool missesDirty=true;
    int tweezerGesture=0;
    double tweezerAngle=-42.;
    QPointF lastRest;
    void reset(){
        tiles.clear();mini={};tinyTargets.clear();
    }
};

Board::Board(): QWidget(nullptr,Qt::Window|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint),
    cache(std::make_unique<Cache>()) {
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(QStringLiteral("赛博拼豆"));
    setAccessibleName(QStringLiteral("拼豆底板"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    compareBefore=FinishArt::button(this,false);
    takePiece=FinishArt::button(this,true);
    connect(compareBefore,&QPushButton::pressed,this,[this]{compareFinish(true);});
    connect(compareBefore,&QPushButton::released,this,[this]{compareFinish(false);});
    connect(takePiece,&QPushButton::clicked,this,[this]{
        if(work&&stage==Stage::Lifting&&!showingBefore)advanceFinish();
    });
    cache->guide.setInterval(33);
    connect(&cache->guide,&QTimer::timeout,this,[this]{
        if(reduced||!isVisible()||cache->guideClock.elapsed()>=2200)cache->guide.stop();
        update(0,qFloor(paperTrack().top())-25,width(),74);
    });
    cache->timer.setTimerType(Qt::PreciseTimer);
    connect(&cache->timer,&QTimer::timeout,this,[this]{
        update(cache->pulse.toAlignedRect().adjusted(-8,-8,8,8));
        if(hovering&&work&&work->tool.cap>1)update(QRect(pointer.toPoint()-QPoint(160,160),QSize(320,320)));
        if(cache->watch.elapsed()>=SettleMs)cache->timer.stop();
    });
    cache->tweezerTimer.setInterval(16);
    cache->tweezerTimer.setTimerType(Qt::PreciseTimer);
    connect(&cache->tweezerTimer,&QTimer::timeout,this,[this]{
        if(!work||reduced||!hovering||stage!=Stage::Editing||work->tool.cap!=1
                ||cache->tweezerClock.elapsed()>=1000)stopTweezers();
        update(QRect(pointer.toPoint()-QPoint(220,220),QSize(440,440)));
    });
}
Board::~Board()=default;

bool Board::canImport() const {
    return work && work->stage==Stage::Editing && !overview && action==Action::None
            && isVisible() && isEnabled();
}

QRectF Board::plateRect() const { return QRectF(rect()).adjusted(8,7,-8,-9); }
QRectF Board::viewport() const {
    // Keep a usable viewport even when a display temporarily reports a tiny work area.
    const auto dx=std::min(Pad,(width()-1)/2),dy=std::min(Pad,(height()-1)/2);
    return QRectF(rect()).adjusted(dx,dy,-dx,-dy);
}
QRect Board::clampFrame(QPointF at,QSize size) const {
    const int x=std::clamp(qRound(at.x()),area.x(),area.x()+area.width()-size.width());
    const int y=std::clamp(qRound(at.y()),area.y(),area.y()+area.height()-size.height());
    return QRect(QPoint(x,y),size);
}
QPoint Board::cornerAt(QPointF pt) const {
    if(!QRectF(rect()).contains(pt)||viewport().contains(pt))return {};
    const auto axis=[](double pos,double length){return pos<34?-1:pos>length-34?1:0;};
    const int x=axis(pt.x(),width()),y=axis(pt.y(),height());
    return x&&y?QPoint(x,y):QPoint();
}
void Board::resizeFromCorner(QPointF delta) {
    // Measure against the press rect and keep the opposite corner absolutely
    // fixed, even when the pointer goes outside the available work area.
    auto frame=startFrame;
    const QPoint d=delta.toPoint();
    const int minW=std::min(MinFrame,area.width()),minH=std::min(MinFrame,area.height());
    if(resizeCorner.x()<0)
        frame.setLeft(std::clamp(startFrame.left()+d.x(),area.left(),startFrame.right()-minW+1));
    else frame.setRight(std::clamp(startFrame.right()+d.x(),startFrame.left()+minW-1,area.right()));
    if(resizeCorner.y()<0)
        frame.setTop(std::clamp(startFrame.top()+d.y(),area.top(),startFrame.bottom()-minH+1));
    else frame.setBottom(std::clamp(startFrame.bottom()+d.y(),startFrame.top()+minH-1,area.bottom()));
    if(frame==work->boardRect)return;
    work->customBoardSize=frame.size();
    work->boardRect=frame;
    setGeometry(frame);
    const auto s=std::min(MaxCell,resizeRatio*fitScale());
    setView(s,viewport().center()-resizeCenter*s);
    if(viewChanged)viewChanged();
}
double Board::fitScale() const {
    const auto view=viewport();
    const auto& p=work->pattern;
    return std::min({view.width()/p.w,view.height()/p.h,MaxCell});
}

// Only local coordinates enter this transform. Wheel, pan, inspect and fit must
// never call setGeometry() or alter the saved frame, even at a zoom limit.
void Board::setView(double scale,QPointF localOrigin) {
    const auto view=viewport();
    const auto& p=work->pattern;
    const double s=std::clamp(scale,fitScale(),MaxCell);
    auto align=[](double desired,double edge,double space,double content){
        return content<=space ? edge+(space-content)*.5
                              : std::clamp(desired,edge+space-content,edge);
    };
    origin={align(localOrigin.x(),view.x(),view.width(),p.w*s),
            align(localOrigin.y(),view.y(),view.height(),p.h*s)};
    work->cell=s;
    work->center=(view.center()-origin)/s;
    cache->missesDirty=true;
    if(stage==Stage::Lifting)layoutFinishButtons();
    cache->timer.stop();
    update();
}

void Board::bind(Work *w,QRect available) {
    cancelGesture();
    history.clear();
    cache->reset();cache->atlas.clear();cache->timer.stop();
    focusCell=-1;
    work=w;
    area=available;
    if(!w){cache->guide.stop();layoutFinishButtons();hide();return;}
    if(!area.isValid())area=screen()->availableGeometry();
    const auto &p=w->pattern;
    const auto n=p.w*p.h;
    if(w->placed.size()!=n)w->placed.fill(0,n);
    if(w->credited.size()!=n)w->credited.resize(n);
    resetStage();
    QPointF center=w->center;
    if(center.x()<0||center.y()<0)center=QPointF(p.w*.5,p.h*.5);
    // Keep a fitted picture fitted. Preserve a user's absolute cell size,
    // except when the previous automatic frame is a known 0.1.5 enlargement.
    const auto prior=w->boardRect.size();
    const auto content=prior-QSize(2*Pad,2*Pad);
    double ratio=0.;
    if(!content.isEmpty()&&w->cell>0){
        const auto previousFit=std::min({MaxCell,double(content.width())/p.w,double(content.height())/p.h});
        if(qFuzzyCompare(w->cell,previousFit))ratio=1.;
        else if(w->customBoardSize.isEmpty()&&w->cell>previousFit&&w->cell<MaxCell
                &&prior.width()<area.width()&&prior.height()<area.height()
                &&prior==fittedFrame(area.size(),p,.90,.94,MaxCell))
            ratio=w->cell/previousFit;
    }
    restoreView(center,ratio);
    refresh();
}
void Board::restoreView(QPointF center,double ratio){
    // An older save may have a monitor-sized frame because 0.1.1 resized it
    // on every scroll. Preserve its desktop centre, never its zoomed extent.
    const auto frame=work->customBoardSize.isEmpty()
        ?fittedFrame(area.size(),work->pattern,AutoFraction,AutoFraction,36.)
        :work->customBoardSize.expandedTo(QSize(MinFrame,MinFrame)).boundedTo(area.size());
    const auto at=area.intersects(work->boardRect)?mid(work->boardRect):mid(area);
    work->boardRect=clampFrame(at-QPointF(frame.width()*.5,frame.height()*.5),frame);
    if(geometry()!=work->boardRect)setGeometry(work->boardRect);
    const auto s=stage==Stage::Editing?std::clamp(ratio>0?ratio*fitScale():work->cell,fitScale(),MaxCell):fitScale();
    setView(s,viewport().center()-center*s);
}
void Board::setArea(QRect available){
    if(!available.isValid()||available==area)return;
    area=available;
    if(!work)return;
    cancelGesture();
    restoreView(work->center,qFuzzyCompare(work->cell,fitScale())?1.:0.);
    if(viewChanged)viewChanged();
}
void Board::fit(){
    if(!work)return;
    cancelGesture();
    const auto& p=work->pattern;
    const double s=fitScale();
    setView(s,viewport().center()-QPointF(p.w*.5,p.h*.5)*s);
    if(viewChanged)viewChanged();
}
QRectF Board::gridRect() const {
    return {origin,QSizeF(work->pattern.w*work->cell,work->pattern.h*work->cell)};
}
QPoint Board::hit(QPointF pos) const{
    const auto view=viewport();
    if(!view.contains(pos)||pos.x()>=view.right()||pos.y()>=view.bottom())return {-1,-1};
    const auto v=(pos-origin)/work->cell;
    return {int(std::floor(v.x())),int(std::floor(v.y()))};
}
void Board::zoom(QPointF globalPos,double steps) {
    if(!work||overview||action!=Action::None||work->stage!=Stage::Editing)return;
    const auto local=globalPos-QPointF(pos());
    const auto uv=(local-origin)/work->cell;
    const auto s=std::clamp(work->cell*std::pow(1.2,steps),fitScale(),MaxCell);
    if(qFuzzyCompare(s,work->cell))return;
    setView(s,local-uv*s);
    updatePointer(local);
    if(viewChanged)viewChanged();
}
void Board::inspect(bool sameColor){
    if(!work||work->stage!=Stage::Editing)return;
    if(sameColor&&(overview||action!=Action::None))return;
    if(sameColor&&!work->tool.color){
        if(hint)hint(QStringLiteral("先从豆盒选择一种颜色"));
        return;
    }
    cancelGesture();
    const auto& p=work->pattern;
    int n=p.w*p.h;
    const bool missing=!work->full();
    if(!sameColor&&missing&&hint)hint(QStringLiteral("还有 %1 颗未拼").arg(work->goal()-work->count()));
    for(int k=1;k<=n;++k){
        const int i=(focusCell+k)%n;
        if(sameColor&&(p.target.at(i)!=work->tool.color||work->placed.at(i)))continue;
        if(!p.target.at(i)||(missing?work->placed.at(i)!=0:work->placed.at(i)==p.target.at(i)))continue;
        focusCell=i;
        const auto s=std::max(work->cell,18.);
        setView(s,viewport().center()-QPointF(i%p.w+.5,i/p.w+.5)*s);
        if(viewChanged)viewChanged();
        return;
    }
    if(sameColor&&hint)hint(QStringLiteral("这个颜色已经没有空格了"));
}

void Board::resetStage(){
    stage=work->stage;
    cache->reset();
    showingBefore=false;
    cache->guide.stop();
    cache->fused={};
    cache->misses.clear();cache->missesDirty=true;
    if(stage==Stage::Covering||stage==Stage::Peeling)cuePaper();
    setAccessibleDescription(FinishArt::instruction(stage));
    layoutFinishButtons();
    heated=0;heatGoal=0;
    if(stage==Stage::Heating){
        const auto n=work->placed.size();
        if(work->heat.size()!=n)work->heat.fill(0,n);
        cache->fused.fill(0,n);
        for(int i=0;i<n;i++)if(work->placed.at(i)){
            ++heatGoal;
            if(quint8(work->heat.at(i))>=Hot){cache->fused[i]=1;++heated;}
        }
    }
}

void Board::refresh(){
    if(!work)return;
    if(reduced)cache->timer.stop();
    if(work->stage!=stage){
        cancelGesture();
        resetStage();
        focusCell=-1;
        if(stage==Stage::Covering)fit();
    }
    const auto& t=work->tool;
    // Keep the selected colour marked even after the last bead is used.
    // Repeated single-bead edits then touch only the affected tile.
    if(reduced||t.cap!=1)stopTweezers();
    int selected=stage==Stage::Editing?t.color:0;
    if(cache->selected!=selected){
        focusCell=-1;
        cache->selected=selected;
        cache->reset();
    }
    if(hovering)updatePointer(pointer);
    update();
}
void Board::invalidate(int index) {
    const int w=work->pattern.w;
    const int edge=cache->edge;
    const int halo=(stage==Stage::Editing||stage==Stage::Heating)?1:0;
    for(int y=std::max(0,index/w-halo)/edge;y<=(index/w+halo)/edge;y++)
        for(int x=std::max(0,index%w-halo)/edge;x<=(index%w+halo)/edge;x++)
            cache->tiles.remove((y<<16)+x);
    if(!cache->mini.isNull()){
        auto* row=reinterpret_cast<QRgb*>(cache->mini.scanLine(index/w));
        row[index%w]=tinyPixel(*work,index);
        // The next zoom-out may need subpixel markers after a placement.
        if(cache->selected>0&&stage==Stage::Editing)cache->mini={};
    }
}
void Board::bounce(QRectF region){
    if(reduced||!isVisible())return;
    if(cache->timer.isActive())update(cache->pulse.toAlignedRect().adjusted(-8,-8,8,8));
    cache->pulse=region;
    cache->watch.start();
    cache->timer.start(16);
}

void Board::stopTweezers(){
    cache->tweezerTimer.stop();
    cache->tweezerClock.invalidate();
}
void Board::animateTweezers(int gesture){
    if(!work||reduced||!hovering||overview||stage!=Stage::Editing||
       work->tool.cap!=1||work->cell<Detail||action==Action::Move||
       action==Action::Resize||action==Action::Pan)return;
    cache->tweezerGesture=gesture;
    cache->lastRest=pointer;
    cache->tweezerClock.start();
    cache->tweezerTimer.start();
}

bool Board::canPlace(QPoint cell,int index,int offset) const{
    if(index<0||!work->pattern.target.at(index)||work->placed.at(index))return false;
    // The first cell is hit directly. Never commit hidden extensions of a
    // multi-tip stroke beyond a zoomed edge where the user cannot inspect them.
    return !offset || hit(origin+(QPointF(cell)+QPointF(.5,.5))*work->cell)==cell;
}
void Board::apply(QPoint cell){
    if(!work||work->stage!=Stage::Editing||overview||work->cell<Detail)return;
    auto& w=*work;
    auto& t=w.tool;
    const auto& p=w.pattern;
    Edit edit;
    edit.before=t;
    const int i=indexOf(p,cell);
    if(i<0||!p.target.at(i))return;
    int added=0;
    QRectF bounds;
    if(t.held==0){
        if(!w.placed.at(i))return;
        if(cache->timer.isActive()){
            cache->timer.stop();
            update(cache->pulse.toAlignedRect().adjusted(-8,-8,8,8));
        }
        bounds={origin+QPointF(cell)*w.cell,QSizeF(w.cell,w.cell)};
        edit.cell[0]=i;
        edit.count=1;
        edit.picked=w.placed.at(i);
        w.placed[i]=0;
        t.color=edit.picked;
        t.held=1;
        invalidate(i);
    }else{
        if(t.color<1||t.color>=p.palette.size())return;
        edit.count=span(t);
        if(edit.count<1)return;
        for(int k=0;k<edit.count;k++){
            const auto pt=cell+direction(t.dir)*k;
            const int index=indexOf(p,pt);
            if(!canPlace(pt,index,k))return;
            edit.cell[k]=index;
            bounds=bounds.united(QRectF(origin+QPointF(pt)*w.cell,QSizeF(w.cell,w.cell)));
        }
        for(int k=0;k<edit.count;k++){
            const int index=edit.cell[k];
            w.placed[index]=char(t.color);
            if(!w.credited.testBit(index)){
                w.credited.setBit(index);
                ++added;
            }
            invalidate(index);
        }
        t.held-=edit.count;
        bounce(bounds);
    }
    if(history.size()>=512)history.pop_front();
    history.push_back(edit);
    animateTweezers(edit.picked?1:2);
    if(focusCell>=0){
        const auto pt=origin+QPointF(focusCell%p.w+.5,focusCell/p.w+.5)*w.cell;
        update(QRectF(pt-QPointF(w.cell,w.cell),QSizeF(w.cell*2,w.cell*2)).toAlignedRect());
    }
    focusCell=-1;
    // Only a colour change invalidates the other target dots. Dirty the
    // landing strip and the previous cursor, including a just-emptied tip.
    if(cache->selected!=t.color)refresh();
    else {
        const int halo=qCeil(w.cell)+2;
        update(bounds.toAlignedRect().adjusted(-halo,-halo,halo,halo));
        if(hovering)updatePointer(pointer);
    }
    if(changed)changed(added,edit.picked?Sound::Pick:Sound::Place);
}
void Board::undo(){
    if(!work||work->stage!=Stage::Editing||overview||history.empty())return;
    cancelGesture();
    auto& t=work->tool;
    Edit edit=history.back();
    history.pop_back();
    for(int k=0;k<edit.count;++k){
        int index=edit.cell[k];
        work->placed[index]=edit.picked;
        invalidate(index);
    }
    if(edit.before.cap==t.cap&&edit.before.tip==t.tip){
        t.held=edit.before.held;
        t.color=edit.before.color;
    }else t.held=0;
    focusCell=-1;
    refresh();
    if(changed)changed(0,edit.picked?Sound::Place:Sound::Pick);
}
void Board::rotateTip(){
    if(!work||work->stage!=Stage::Editing||overview||action!=Action::None)return;
    auto& t=work->tool;
    if(t.cap==1)return;
    t.dir=(t.dir+1)%4;
    refresh();
    if(viewChanged)viewChanged();
}
void Board::returnHeld(){
    if(!work||work->stage!=Stage::Editing||overview||!work->tool.held)return;
    action=Action::None;
    work->tool.held=0;
    refresh();
    if(viewChanged)viewChanged();
}

void Board::advanceFinish(){
    if(!work)return;
    auto& w=*work;
    Sound sound=Sound::Paper;
    switch(w.stage){
    case Stage::Covering:
        w.paper=1;w.peel=0;w.heat.fill(0,w.placed.size());
        w.stage=Stage::Heating;break;
    case Stage::Heating:
        for(int i=0;i<w.placed.size();i++)if(w.placed.at(i))w.heat[i]=char(255);
        sound=Sound::Iron;w.stage=Stage::Peeling;break;
    case Stage::Peeling:
        w.peel=1;sound=Sound::Peel;w.stage=Stage::Lifting;break;
    case Stage::Lifting: if(lift)lift();return;
    default:return;
    }
    refresh();
    if(changed)changed(0,sound);
}
void Board::updateSheet(QPointF at){
    bool cover=action==Action::Cover;
    double& fraction=cover?work->paper:work->peel;
    double dx=(at.x()+x()-pressGlobal.x())/paperTravel;
    fraction=std::clamp(startFraction+dx,0.,1.);
    if(fraction>=.95){advanceFinish();return;}
    update();
    if(viewChanged)viewChanged();
}
void Board::heatSegment(QPointF a,QPointF b){
    auto& w=*work;
    auto& p=w.pattern;
    const auto r=ironRadius(p,w.cell);
    a=(a-origin)/w.cell;b=(b-origin)/w.cell;
    const auto ab=b-a;
    const auto d2=QPointF::dotProduct(ab,ab);
    const int x0=std::max(0,int(std::floor(std::min(a.x(),b.x())-r)));
    const int x1=std::min(p.w,int(std::ceil(std::max(a.x(),b.x())+r)));
    const int y0=std::max(0,int(std::floor(std::min(a.y(),b.y())-r)));
    const int y1=std::min(p.h,int(std::ceil(std::max(a.y(),b.y())+r)));
    bool any=false;
    for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
        const int i=y*p.w+x;
        if(!w.placed.at(i))continue;
        int before=quint8(w.heat.at(i));
        if(before==255)continue;
        const auto delta=QPointF(x+.5,y+.5)-a;
        const double t=d2>0?std::clamp(QPointF::dotProduct(delta,ab)/d2,0.,1.):0.;
        const auto z=delta-t*ab;
        const double weight=1.-QPointF::dotProduct(z,z)/(r*r);
        if(weight<=0)continue;
        const int after=std::min(255,before+std::max(1,qRound(weight*450)));
        if(before<Hot&&after>=Hot){
            cache->fused[i]=1;++heated;
            cache->missesDirty=true;
        }
        w.heat[i]=char(after);
        invalidate(i);
        any=true;
    }
    if(!any)return;
    if(heatGoal>0&&heated*100>=98*heatGoal){advanceFinish();return;}
    update();
    if(viewChanged)viewChanged();
}

void Board::cancelGesture(){
    if(showingBefore){compareBefore->setDown(false);compareFinish(false);}
    action=Action::None;
    cache->timer.stop();
    stopTweezers();
    overview=false;
    hovering=false;
    unsetCursor();
    update();
}
bool Board::event(QEvent* ev){
    switch(ev->type()){
    case QEvent::Show:
        if(work&&(stage==Stage::Covering||stage==Stage::Peeling))cuePaper();
        break;
    case QEvent::ToolTip:{
        const auto *help=static_cast<QHelpEvent*>(ev);
        if(work&&!overview&&stage==Stage::Editing&&!cornerAt(help->pos()).isNull()){
            QToolTip::showText(help->globalPos(),QStringLiteral("拖动调整底板大小，双击恢复自动适配"),this);
            return true;
        }
        break;
    }
    case QEvent::Hide:
        cache->guide.stop();
        cache->reset();cache->timer.stop();cache->atlas.clear();cache->plate={};
        [[fallthrough]];
    case QEvent::FocusOut:
    case QEvent::WindowDeactivate:
    case QEvent::UngrabMouse:
        cancelGesture();break;
    default:break;
    }
    return QWidget::event(ev);
}
void Board::closeEvent(QCloseEvent* e){
    cancelGesture();
    QWidget::closeEvent(e);
}
void Board::keyPressEvent(QKeyEvent* e){
    if(!work||work->stage!=Stage::Editing){e->ignore();return;}
    if(e->matches(QKeySequence::Undo)){undo();return;}
    if(e->modifiers()!=Qt::NoModifier){e->ignore();return;}
    switch(e->key()){
    case Qt::Key_Space:
        if(!e->isAutoRepeat()){
            cancelGesture();overview=true;setCursor(Qt::ArrowCursor);update();
        }
        return;
    case Qt::Key_R:if(!e->isAutoRepeat())rotateTip();return;
    case Qt::Key_N:if(!e->isAutoRepeat())inspect(true);return;
    default:e->ignore();return;
    }
}
void Board::keyReleaseEvent(QKeyEvent* e) {
    if(e->key()==Qt::Key_Space&&!e->isAutoRepeat()&&overview){
        overview=false;updatePointer(mapFromGlobal(QCursor::pos()));update();
    }else e->ignore();
}
void Board::wheelEvent(QWheelEvent* e){
    if(!e->pixelDelta().isNull())zoom(e->globalPosition(),e->pixelDelta().y()/60.);
    else zoom(e->globalPosition(),e->angleDelta().y()/120.);
    e->accept();
}
void Board::mouseDoubleClickEvent(QMouseEvent* e){
    if(!work||overview)return;
    if(e->button()==Qt::MiddleButton&&stage==Stage::Editing)fit();
    else if(e->button()==Qt::LeftButton&&stage==Stage::Editing&&!cornerAt(e->position()).isNull()){
        cancelGesture();
        work->customBoardSize={};
        restoreView(work->center,work->cell/fitScale());
        if(viewChanged)viewChanged();
    }
    else mousePressEvent(e);
}
void Board::mousePressEvent(QMouseEvent* e){
    if(!work||overview||action!=Action::None)return;
    setFocus(Qt::MouseFocusReason);
    const auto pt=e->position();
    pressGlobal=e->globalPosition();
    if(e->button()==Qt::RightButton){returnHeld();return;}
    const bool left=e->button()==Qt::LeftButton;
    if(stage==Stage::Editing&&(e->button()==Qt::MiddleButton||(left&&e->modifiers().testFlag(Qt::AltModifier)))){
        action=Action::Pan;
        dragStart=origin;
    }else if(!left)return;
    else if(stage==Stage::Editing){
        pressCell=hit(pt);
        resizeCorner=cornerAt(pt);
        if(!resizeCorner.isNull()){
            action=Action::Resize;
            startFrame=work->boardRect;
            resizeCenter=work->center;
            resizeRatio=work->cell/fitScale();
        }else if(!viewport().contains(pt)&&plateRect().contains(pt)){
            action=Action::Move;
            dragStart=QPointF(pos());
        }else if(indexOf(work->pattern,pressCell)<0)return;
        else if(work->cell<Detail){
            if(hint)hint(QStringLiteral("滚轮放大到每格 8 像素后就能拼豆"));
        }else action=Action::Edit;
    }else if(stage==Stage::Covering||stage==Stage::Peeling){
        bool cover=stage==Stage::Covering;
        startFraction=cover?work->paper:work->peel;
        if(paperHit(pt)){
            // The label is part of the grip. A drag starting at its far end
            // can still reach 100% without moving outside the window.
            const auto track=paperTrack();
            paperTravel=std::clamp((track.right()-pt.x())/std::max(.05,1.-startFraction),
                                   std::min(36.,track.width()),track.width());
            action=cover?Action::Cover:Action::Peel;
            cache->guide.stop();update();
        }else cuePaper();
    }else if(stage==Stage::Heating){
        action=Action::Heat;
        lastHeat=pt;
        heatSegment(pt,pt);
    }else if(stage==Stage::Lifting){
        const int i=indexOf(work->pattern,hit(pt));
        if(i>=0&&work->placed.at(i))action=Action::Lift;
    }
    updatePointer(pt);
}
void Board::mouseMoveEvent(QMouseEvent* e) {
    if(!work||overview)return;
    switch(action){
    case Action::Pan:{
        const auto previous=origin;
        setView(work->cell,dragStart+e->globalPosition()-pressGlobal);
        if(origin!=previous&&viewChanged)viewChanged();
        break;
    }
    case Action::Move:{
        auto frame=clampFrame(dragStart+e->globalPosition()-pressGlobal,size());
        if(frame!=work->boardRect){
            work->boardRect=frame;
            move(frame.topLeft());
            if(viewChanged)viewChanged();
        }
        break;
    }
    case Action::Resize:resizeFromCorner(e->globalPosition()-pressGlobal);break;
    case Action::Cover:case Action::Peel:updateSheet(e->position());break;
    case Action::Heat:
        heatSegment(lastHeat,e->position());lastHeat=e->position();break;
    default:break;
    }
    // Use the same fractional local coordinates as press/release. Only a
    // frame move/resize can change the widget origin during this event.
    updatePointer(action==Action::Move||action==Action::Resize
                  ?e->globalPosition()-QPointF(pos()):e->position());
}
void Board::mouseReleaseEvent(QMouseEvent* e){
    if(!work||overview||action==Action::None)return;
    if(action==Action::Pan&&(e->buttons()&(Qt::LeftButton|Qt::MiddleButton)))return;
    if(action!=Action::Pan&&e->button()!=Qt::LeftButton)return;
    const auto pt=e->position();
    if(action==Action::Cover||action==Action::Peel)updateSheet(pt);
    else if(action==Action::Heat&&lastHeat!=pt)heatSegment(lastHeat,pt);
    const auto ended=action;
    action=Action::None;
    if(ended==Action::Cover||ended==Action::Peel)cuePaper();
    if(ended==Action::Heat)update();
    updatePointer(pt);
    if(ended==Action::Edit&&pressCell==hit(pt))apply(pressCell);
    if(ended==Action::Lift){
        const int i=indexOf(work->pattern,hit(pt));
        if(i>=0&&work->placed.at(i))advanceFinish();
    }
}
void Board::leaveEvent(QEvent*) {
    stopTweezers();hovering=false;unsetCursor();update();
}
void Board::updatePointer(QPointF pt) {
    if(!work)return;
    const auto dirty=[this](QPointF at){
        double s=work->cell;
        double d=std::max(220.,s*1.4);
        if(stage==Stage::Heating)d=std::max(d,s*ironRadius(work->pattern,s)+12);
        QRectF region(at-QPointF(d,d),QSizeF(2*d,2*d));
        if(work->tool.held>1)
            region=region.united(region.translated(QPointF(direction(work->tool.dir))*s*span(work->tool)));
        update(region.toAlignedRect());
    };
    const bool wasInside=hovering&&indexOf(work->pattern,hit(pointer))>=0;
    if(hovering)dirty(pointer);
    if(stage==Stage::Heating){
        update(0,0,width(),56);
        update(0,height()-56,width(),56);
    }
    pointer=pt;
    hovering=QRectF(rect()).contains(pt);
    if(!hovering||overview){stopTweezers();unsetCursor();return;}
    if(action==Action::Move||action==Action::Pan)setCursor(Qt::ClosedHandCursor);
    else if(stage==Stage::Editing){
        auto corner=action==Action::Resize?resizeCorner:cornerAt(pt);
        if(!corner.isNull())setCursor(corner.x()==corner.y()?Qt::SizeFDiagCursor:Qt::SizeBDiagCursor);
        else if(!viewport().contains(pt)&&plateRect().contains(pt))setCursor(Qt::SizeAllCursor);
        else if(indexOf(work->pattern,hit(pt))<0)setCursor(Qt::ArrowCursor);
        else if(work->cell<Detail)setCursor(Qt::OpenHandCursor);
        else {
            setCursor(Qt::BlankCursor);
            if((!wasInside||QLineF(cache->lastRest,pointer).length()>48.)&&
               (!cache->tweezerClock.isValid()||cache->tweezerGesture==0||cache->tweezerClock.elapsed()>300))
                animateTweezers(!wasInside&&work->tool.held?1:0);
        }
    }else if(stage==Stage::Covering||stage==Stage::Peeling){
        setCursor(action!=Action::None?Qt::ClosedHandCursor:paperHit(pt)?Qt::OpenHandCursor:Qt::ArrowCursor);
    }else if(stage==Stage::Heating)setCursor(Qt::BlankCursor);
    else setCursor(Qt::PointingHandCursor);
    dirty(pt);
}

void Board::drawGrid(QPainter& q,QRectF grid,double s,QRect clip){
    auto& w=*work;
    const auto& p=w.pattern;
    q.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto region=grid.intersected(QRectF(clip));
    if(region.isEmpty())return;
    if(s<3){
        if(cache->mini.isNull()){
            cache->tinyTargets.clear();
            QImage result(p.w,p.h,QImage::Format_ARGB32_Premultiplied);
            result.fill(Qt::transparent);
            for(int y=0;y<p.h;y++){
                auto *out=reinterpret_cast<QRgb*>(result.scanLine(y));
                for(int x=0;x<p.w;x++){
                    const int index=y*p.w+x;
                    out[x]=tinyPixel(w,index,showingBefore);
                    if(cache->selected>0&&cache->tinyTargets.size()<=SparseLimit
                       &&p.target.at(index)==cache->selected&&!w.placed.at(index))
                        cache->tinyTargets.append(QPointF(x+.5,y+.5));
                }
            }
            cache->mini=result;
        }
        q.drawImage(grid,cache->mini);
        if(!cache->tinyTargets.empty()&&cache->tinyTargets.size()<=SparseLimit){
            // A single target must survive when several cells share a pixel.
            // Dense selections already read clearly in the image. Do not
            // submit potentially hundreds of thousands of vector strokes.
            q.save();
            q.translate(grid.topLeft());q.scale(s,s);
            const double d=cache->tinyTargets.size()<32?4.5:2.6;
            q.setPen(QPen(QColor(255,255,255,235),(d+2.)/s,Qt::SolidLine,Qt::RoundCap));
            q.drawPoints(cache->tinyTargets);
            q.setPen(QPen(BeadArt::guideInk(),d/s,Qt::SolidLine,Qt::RoundCap));
            q.drawPoints(cache->tinyTargets);
            q.restore();
        }
        return;
    }
    int unit=128;
    for(int v:{4,6,8,12,16,24,32,48,64,96,128})if(s*devicePixelRatioF()<=v){unit=v;break;}
    if(cache->unit!=unit){
        cache->tiles.clear();cache->unit=unit;cache->edge=std::min(32,512/unit);
    }
    const auto edge=cache->edge;
    const auto start=region.topLeft()-grid.topLeft();
    const auto end=region.bottomRight()-grid.topLeft();
    const double tile=s*edge;
    for(int ty=int(start.y()/tile);ty*tile<end.y();ty++)
    for(int tx=int(start.x()/tile);tx*tile<end.x();tx++){
        const int key=(ty<<16)+tx;
        auto *img=cache->tiles.object(key);
        if(!img){
            img=new QImage(unit*edge,unit*edge,QImage::Format_ARGB32_Premultiplied);
            img->fill(Qt::transparent);
            QPainter b(img);
            if(unit>=6){
                // Include a one-cell halo. A cast can cross a cached tile
                // seam even though its bead belongs entirely to the neighbour.
                const auto& stamp=BeadArt::castShadow(unit);
                for(int y=ty?-1:0;y<=edge&&ty*edge+y<p.h;y++)
                for(int x=tx?-1:0;x<=edge&&tx*edge+x<p.w;x++){
                    const int i=(ty*edge+y)*p.w+tx*edge+x;
                    if(!w.placed.at(i))continue;
                    const int heat=showingBefore?0:heatAt(w,i);
                    b.setOpacity(1.-heat*.175);
                    b.drawImage(QRect((x-1)*unit,(y-1)*unit,3*unit,3*unit),stamp);
                }
                b.setOpacity(1.);
            }
            for(int y=0;y<edge&&ty*edge+y<p.h;y++)
            for(int x=0;x<edge&&tx*edge+x<p.w;x++){
                const int i=(ty*edge+y)*p.w+tx*edge+x;
                const int placed=w.placed.at(i);
                const int c=placed?placed:p.target.at(i);
                const auto hot=placed&&!showingBefore?heatAt(w,i):0;
                const int sides=hot?BeadArt::neighbours(stage==Stage::Heating?cache->fused:w.placed,i,p.w):0;
                b.drawImage(x*unit,y*unit,cache->atlas.image(unit,c,p.palette.at(c),placed!=0,
                            !placed&&c&&c==cache->selected,hot,sides,false,
                            !placed&&c&&cache->selected>0&&c!=cache->selected,i));
            }
            b.end();
            cache->tiles.insert(key,img,1+int(img->sizeInBytes()/1024));
        }
        // Adjoining raster tiles must cover each output pixel exactly once.
        const bool aa=q.testRenderHint(QPainter::Antialiasing);
        q.setRenderHint(QPainter::Antialiasing,false);
        q.drawImage(QRectF(grid.topLeft()+QPointF(tx*tile,ty*tile),QSizeF(tile,tile)),*img);
        q.setRenderHint(QPainter::Antialiasing,aa);
    }
}
void Board::drawBounce(QPainter& q){
    // The logical stroke is already committed. Animate the last stroke only,
    // with two short ballistic hops and a brief compression at first contact.
    const auto& edit=history.back();
    q.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto& p=work->pattern;
    double t=std::min(1.,cache->watch.elapsed()/double(SettleMs));
    const double step=work->cell;
    const double local=t<.68?t/.68:(t-.68)/.32;
    const double lift=4*local*(1-local)*(t<.68?1.:.18);
    const double press=std::max(0.,1-t*6);
    const double rise=std::min(4.5,step*.115)*lift;
    for(int i=0;i<edit.count;++i){
        const int index=edit.cell[i];
        const int id=work->placed.at(index);
        const auto c=origin+QPointF(index%p.w+.5,index/p.w+.5)*step;
        const double w=step*(1+.045*press+.026*lift), h=step*(1-.095*press+.026*lift);
        const auto& sprite=cache->atlas.image(cache->unit,id,p.palette.at(id),true,false,0,0,false,false,index);
        q.drawImage(QRectF(c.x()-w*.5,c.y()+step*.5-h-rise,w,h),sprite);
    }
}
void Board::paintEvent(QPaintEvent* e){
    if(!work)return;
    QPainter q(this);
    q.setRenderHint(QPainter::Antialiasing);
    const auto dpi=devicePixelRatioF();
    const QSize pixels(qCeil(width()*dpi),qCeil(height()*dpi));
    if(cache->plate.size()!=pixels||cache->plate.devicePixelRatio()!=dpi){
        cache->plate=QImage(pixels,QImage::Format_ARGB32_Premultiplied);
        cache->plate.setDevicePixelRatio(dpi);
        cache->plate.fill(Qt::transparent);
        QPainter b(&cache->plate);
        BeadArt::plate(b,plateRect(),std::clamp(std::min(width(),height())*.060,22.,42.));
    }
    q.drawImage(QPointF(),cache->plate);
    if(!overview&&stage==Stage::Editing){
        const auto r=plateRect();
        const auto corner=action==Action::Resize?resizeCorner:hovering?cornerAt(pointer):QPoint{};
        for(int x:{-1,1})for(int y:{-1,1}){
            const double offset=std::clamp((std::min(width(),height())-340)*.014,0.,5.);
            const QPointF edge(x<0?r.left()+offset:r.right()-offset,
                               y<0?r.top()+offset:r.bottom()-offset);
            BeadArt::grip(q,edge,{x,y},corner==QPoint(x,y));
        }
    }
    const auto& p=work->pattern;
    const auto view=viewport();
    double s=work->cell;
    auto g=gridRect();
    if(overview){
        s=fitScale();
        g=QRectF(0,0,s*p.w,s*p.h);
        g.moveCenter(view.center());
    }
    q.save();
    q.setClipRect(view);
    const bool settling=cache->timer.isActive()&&!reduced&&!overview&&!history.empty()
                      &&stage==Stage::Editing&&s>=Detail;
    if(settling){
        q.save();
        q.setClipRegion(QRegion(view.toRect()).subtracted(cache->pulse.toRect()),Qt::IntersectClip);
    }
    drawGrid(q,g,s,view.toAlignedRect().intersected(e->rect()));
    if(settling){
        q.restore();
        drawBounce(q);
    }
    q.restore();
    if(overview){
        const auto before=view.intersected(gridRect()).translated(-origin);
        const auto ratio=s/work->cell;
        const QRectF mark(g.topLeft()+before.topLeft()*ratio,before.size()*ratio);
        q.setPen(QPen(QColor(94,149,146),1.6));
        q.setBrush(QColor(199,251,243,45));q.drawRect(mark);
        return;
    }
    if(stage!=Stage::Editing){drawFinish(q);return;}
    if(focusCell>=0){
        const auto pt=origin+QPointF(focusCell%p.w+.5,focusCell/p.w+.5)*s;
        q.setBrush(Qt::NoBrush);
        q.setPen(QPen(QColor(255,255,243),4));q.drawEllipse(pt,s*.64,s*.64);
        q.setPen(QPen(QColor(199,89,57),2));q.drawEllipse(pt,s*.64,s*.64);
    }
    if(hovering&&s>=Detail&&action!=Action::Move&&action!=Action::Pan&&action!=Action::Resize)drawHover(q);
}

QImage renderLooseBeads(const Pattern& p,const QByteArray& placed,int maxSide,bool tight,bool onPaper){
    const auto& cells=placed.isEmpty()?p.target:placed;
    if(p.w<1||p.h<1||p.w>512||p.h>512||cells.size()!=p.w*p.h||maxSide<1)return {};
    QRect bounds(0,0,p.w,p.h);
    if(tight){
        bounds={};
        for(int i=0;i<cells.size();++i)if(cells.at(i))bounds|=QRect(i%p.w,i/p.w,1,1);
        if(bounds.isEmpty())return {};
    }
    const int side=std::min(maxSide,4096);
    const double pad=tight?.9:0.;
    const double pitch=side/(std::max(bounds.width(),bounds.height())+2*pad);
    const auto output=QSize(std::max(1,qRound((bounds.width()+2*pad)*pitch)),
                            std::max(1,qRound((bounds.height()+2*pad)*pitch)));
    // At small sizes, rasterise the whole assembly at double resolution
    // before shrinking it. Fractional cell boundaries then share coverage.
    const int samples=pitch>=1.5&&pitch<12&&side<=1536?2:1;
    const double step=pitch*samples;
    const int unit=std::clamp(qCeil(step),4,128);
    QImage out(output*samples,QImage::Format_ARGB32_Premultiplied);
    if(out.isNull())return {};
    out.fill(Qt::transparent);
    QPainter q(&out);
    q.setRenderHint(QPainter::Antialiasing,step>=3);
    q.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto& stamp=BeadArt::castShadow(unit);
    // A punched hole remains transparent on every backing. Remove the
    // shadows from its centre before painting the bevel and inner wall.
    for(int pass=step<3?2:0;pass<3;pass++){
        // On a real sheet the recessed hole reveals shadowed paper. A
        // transparent export instead needs the centre of each hole cut out.
        if(pass==1&&onPaper)continue;
        q.setCompositionMode(pass==1?QPainter::CompositionMode_DestinationOut:QPainter::CompositionMode_SourceOver);
        q.setPen(Qt::NoPen);q.setBrush(Qt::black);
        BeadArt::Atlas atlas;
        for(int y=0;y<bounds.height();y++)for(int x=0;x<bounds.width();x++){
            const int index=(bounds.top()+y)*p.w+bounds.left()+x;
            const int id=cells.at(index);
            if(id<=0||id>=p.palette.size())continue;
            const QRectF dest((x+pad)*step,(y+pad)*step,step,step);
            if(pass==0)q.drawImage(dest.adjusted(-step,-step,step,step),stamp);
            else if(pass==1)q.drawEllipse(dest.center(),step*.22,step*.22);
            else if(step<3)q.fillRect(dest,p.palette.at(id));
            else q.drawImage(dest,atlas.image(unit,id,p.palette.at(id),true,false,0,0,!onPaper,false,index,onPaper));
        }
    }
    q.end();
    if(samples>1)return out.scaled(output,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    return out;
}

QImage renderBeads(const Pattern& p,const QByteArray& placed,int maxSide,bool finished){
    if(p.w<=0||p.h<=0||p.target.size()!=p.w*p.h||maxSide<1)return {};
    const auto& cells=placed.isEmpty()?p.target:placed;
    if(cells.size()!=p.target.size())return {};
    QRect bounds(0,0,p.w,p.h);
    if(finished){
        bounds={};
        for(int i=0;i<cells.size();++i)if(cells.at(i))bounds|=QRect(i%p.w,i/p.w,1,1);
        if(!bounds.isValid())return {};
    }
    int side=std::min(maxSide,4096);
    const auto pad=finished?0.:std::min(16.,side*.05);
    const auto s=(side-2*pad)/std::max(bounds.width(),bounds.height());
    const auto unit=std::clamp(int(std::ceil(s)),4,128);
    QImage out(std::max(1,qRound(bounds.width()*s+2*pad)),std::max(1,qRound(bounds.height()*s+2*pad)),
               QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter q(&out);
    q.setRenderHint(QPainter::Antialiasing);
    q.setRenderHint(QPainter::SmoothPixmapTransform);
    if(!finished)BeadArt::plate(q,QRectF(out.rect()).adjusted(pad*.34,pad*.34,-pad*.34,-pad*.34),pad*.8);
    if(s<3){
        QImage tiny(bounds.size(),QImage::Format_ARGB32_Premultiplied);
        tiny.fill(Qt::transparent);
        for(int y=0;y<bounds.height();y++){
            auto* row=reinterpret_cast<QRgb*>(tiny.scanLine(y));
            for(int x=0;x<bounds.width();x++){
                int i=(y+bounds.top())*p.w+x+bounds.left();
                int id=cells.at(i)?cells.at(i):p.target.at(i);
                if(!id||(finished&&!cells.at(i))||id<0||id>=p.palette.size())continue;
                const auto c=p.palette.at(id);
                row[x]=(cells.at(i)?c:BeadArt::field(c)).rgb();
            }
        }
        q.drawImage(QRectF(pad,pad,bounds.width()*s,bounds.height()*s),tiny);
        q.end();
        return out;
    }
    BeadArt::Atlas atlas;
    if(!finished&&s>=5){
        const auto& stamp=BeadArt::castShadow(unit);
        for(int y=0;y<p.h;++y)for(int x=0;x<p.w;++x){
            if(cells.at(y*p.w+x))q.drawImage(QRectF(pad+(x-1)*s,pad+(y-1)*s,3*s,3*s),stamp);
        }
    }
    if(finished)q.setRenderHint(QPainter::Antialiasing,false);
    for(int y=bounds.top();y<=bounds.bottom();y++)
    for(int x=bounds.left();x<=bounds.right();x++){
        int i=y*p.w+x;
        int id=cells.at(i)?cells.at(i):p.target.at(i);
        if((finished&&!cells.at(i))||id<0||id>=p.palette.size())continue;
        const auto col=p.palette.at(id);
        QRectF dst(pad+(x-bounds.x())*s,pad+(y-bounds.y())*s,s,s);
        q.drawImage(dst,atlas.image(unit,id,col,cells.at(i)!=0,false,finished?4:0,
                         finished?BeadArt::neighbours(cells,i,p.w):0,finished,false,i));
    }
    q.end();
    return out;
}

void Board::drawHover(QPainter& q) {
    auto& w=*work;
    auto& t=w.tool;
    const auto start=hit(pointer);
    if(indexOf(w.pattern,start)<0)return;
    double s=w.cell;
    QPointF blocked;
    q.setBrush(Qt::NoBrush);
    for(int k=0;k<std::max(1,span(t));k++){
        auto pt=start+direction(t.dir)*k;
        const auto i=indexOf(w.pattern,pt);
        auto at=origin+QPointF(pt)*s+QPointF(s*.5,s*.5);
        if(!t.held&&(i<0||!w.placed.at(i)))break;
        bool bad=t.held&&!canPlace(pt,i,k);
        bool mismatch=!bad&&t.held&&w.pattern.target.at(i)!=t.color;
        if(i<0||(bad&&k&&hit(at)!=pt)){
            // An off-board conflict can fall entirely outside a zoomed window.
            // Pin its cross to the closest edge of the physical rim instead.
            const auto v=viewport().adjusted(-8,-8,8,8);
            at.setX(std::clamp(at.x(),v.left(),v.right()));
            at.setY(std::clamp(at.y(),v.top(),v.bottom()));
            const auto d=std::min(6.,s*.4);
            q.setPen(QPen(QColor(180,59,39),2,Qt::SolidLine,Qt::RoundCap));
            q.drawLine(at-QPointF(d,d),at+QPointF(d,d));
            q.drawLine(at-QPointF(d,-d),at+QPointF(d,-d));
            break;
        }
        q.save();
        q.setClipRect(viewport());
        if(!bad&&t.held&&t.cap!=1){
            q.save();
            q.translate(at);q.scale(s*.009,s*.009);q.setOpacity(.68);
            BeadArt::bead(q,w.pattern.palette.at(t.color));
            q.restore();
        }
        q.setPen(QPen(bad?QColor(190,83,59):mismatch?QColor(190,129,51):QColor(53,151,130),1.6,
                      mismatch?Qt::DashLine:Qt::SolidLine));
        q.drawEllipse(at,s*.47,s*.47);
        if(bad&&t.cap==1)blocked=at;
        else if(bad){
            double d=s*.21;
            q.drawLine(at-QPointF(d,d),at+QPointF(d,d));
            q.drawLine(at-QPointF(d,-d),at+QPointF(d,-d));
        }
        q.restore();
    }
    const double u=cache->timer.isActive()&&!reduced?std::max(0.,1-cache->watch.elapsed()/double(SettleMs)):0.;
    // The guide marks the destination cell. The jaws and the actual bead
    // follow the pointer continuously, including over occupied or empty pegs.
    BeadArt::toolCursor(q,w,pointer,size(),action==Action::Edit&&!reduced,u*u,
                        cache->tweezerGesture,reduced||!cache->tweezerClock.isValid()?1500.:
                        double(cache->tweezerClock.elapsed()),&cache->tweezerAngle);
    if(!blocked.isNull()){
        // Keep the warning readable over the actual bead held in the jaws.
        const auto d=std::clamp(s*.22,2.8,10.);
        q.save();q.setClipRect(viewport());
        for(int line:{4,2}){
            q.setPen(QPen(line==4?QColor(255,252,235):QColor(181,48,30),
                          line,Qt::SolidLine,Qt::RoundCap));
            q.drawLine(blocked-QPointF(d,d),blocked+QPointF(d,d));
            q.drawLine(blocked-QPointF(d,-d),blocked+QPointF(d,-d));
        }
        q.restore();
    }
}
void Board::resizeEvent(QResizeEvent* e){
    QWidget::resizeEvent(e);
    layoutFinishButtons();
}

void Board::layoutFinishButtons(){
    const bool show=work&&stage==Stage::Lifting;
    if(show){
        const bool compact=width()<272;
        const int gap=compact?5:9;
        const int left=compact?std::min(78,width()/2-10):122;
        const int right=compact?std::min(66,width()/2-18):100;
        const int x=(width()-left-gap-right)/2;
        compareBefore->setText(compact?(showingBefore?"松开返回":"按住对比"):
                                        (showingBefore?"熨前 · 松开返回":"按住看熨烫前"));
        takePiece->setText(compact?"取下":"取下作品");
        // Respect the actual silhouette, including full-bleed rectangular
        // charts. Both views must show the very last row at the same scale.
        int end=work->placed.size();
        while(end>0&&!work->placed.at(end-1))--end;
        const auto bottom=origin.y()+std::ceil(double(end)/work->pattern.w)*work->cell;
        const int room=std::max(Pad,qFloor(height()-bottom));
        const int h=std::min(compact?28:32,room-4);
        const int y=height()-h-std::min(11,room-h);
        compareBefore->setGeometry(x,y,left,h);
        takePiece->setGeometry(x+left+gap,y,right,h);
    }
    compareBefore->setVisible(show);takePiece->setVisible(show);
}

void Board::compareFinish(bool before){
    if(before==showingBefore||!work||stage!=Stage::Lifting)return;
    showingBefore=before;
    // This is only a material preview. Never change the artwork, camera,
    // heat values or progress, even when the application loses focus.
    cache->reset();layoutFinishButtons();update();
}

QRectF Board::paperTrack() const{
    auto track=gridRect();
    const auto view=viewport();
    const auto minSize=QSizeF(160,68).boundedTo(view.size());
    track.setSize(track.size().expandedTo(minSize));
    track.moveCenter(view.center());
    return track;
}
bool Board::paperHit(QPointF pt)const{
    if(!work||(stage!=Stage::Covering&&stage!=Stage::Peeling))return false;
    const bool peel=stage==Stage::Peeling;
    const double fraction=peel?work->peel:work->paper;
    const auto track=paperTrack();
    const auto guide=FinishArt::pull(size(),track,fraction,peel,false);
    const auto edge=track.left()+track.width()*fraction;
    return guide.box().adjusted(-4,-4,4,4).contains(pt)||
           std::abs(pt.x()-edge)<=std::max(34.,work->cell);
}
void Board::cuePaper(){
    if(!reduced&&isVisible()){
        cache->guideClock.start();
        cache->guide.start();
    }
    update();
}

void Board::drawFinish(QPainter& q){
    if(stage==Stage::Lifting||stage==Stage::Finished)return;
    if(stage==Stage::Covering||stage==Stage::Peeling){
        const bool peel=stage==Stage::Peeling,drag=action==Action::Cover||action==Action::Peel;
        const double fraction=peel?work->peel:work->paper;
        const auto track=paperTrack();
        FinishArt::sheet(q,track,fraction,peel);
        const auto guide=FinishArt::pull(size(),track,fraction,peel,drag);
        const double phase=!reduced&&cache->guide.isActive()?(cache->guideClock.elapsed()%1100)/1100.:-1.;
        FinishArt::pullGuide(q,guide,track.right(),phase,drag||(hovering&&paperHit(pointer)),drag);
        return;
    }

    const auto g=paperTrack().adjusted(-8,-8,8,8);
    q.setPen(QPen(QColor(255,255,243,234),1.45));
    q.setBrush(QColor(255,255,249,58));
    q.drawRoundedRect(g,5,5);
    const bool pressing=action==Action::Heat;
    const auto remaining=heatGoal-heated;
    const bool marked=heated>0&&remaining>0&&remaining<=std::max(3,heatGoal/8);
    if(marked){
        // Keep small missed patches legible even when a single pixel covers
        // several beads. A ring is always anchored on an actual cold bead.
        q.setBrush(Qt::NoBrush);
        const auto s=work->cell,r=std::clamp(s*.45,5.,20.);
        if(cache->missesDirty){
            cache->misses.clear();
            const double pitch=std::max(22.,ironRadius(work->pattern,s)*s*.85);
            const int columns=qCeil(width()/pitch)+1;
            QBitArray used(columns*(qCeil(height()/pitch)+1));
            for(int i=0;i<work->placed.size();++i){
                if(!work->placed.at(i)||cache->fused.at(i))continue;
                const auto at=origin+QPointF(i%work->pattern.w+.5,i/work->pattern.w+.5)*s;
                const int zone=qFloor(at.x()/pitch)+columns*qFloor(at.y()/pitch);
                if(!used.testBit(zone)){used.setBit(zone);cache->misses.append(at);}
            }
            cache->missesDirty=false;
        }
        for(const auto& at:cache->misses){
            q.setPen(QPen(QColor("#fffdf2"),3.7));q.drawEllipse(at,r,r);
            q.setPen(QPen(QColor("#147569"),1.9));q.drawEllipse(at,r,r);
        }
    }
    const auto radius=ironRadius(work->pattern,work->cell)*work->cell;
    if(hovering)BeadArt::iron(q,pointer,radius,pressing);
    const bool above=hovering&&pointer.y()>height()-std::min(height()*.46,radius+55.);
    FinishArt::heatGuide(q,size(),above,heated,heatGoal,pressing,marked);
}
