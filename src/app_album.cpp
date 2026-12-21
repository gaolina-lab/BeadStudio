#include "app.h"
using namespace ui;
namespace {
QScreen* matching(const QString &name){
    for(auto s:qApp->screens())if(s->name()==name)return s;
    return qApp->primaryScreen();
}
QPoint centerFor(QRect a,const Placement& z){
    return a.topLeft()+QPoint(qRound(z.nx*a.width()),qRound(z.ny*a.height()));
}
QRect inside(QSize size,QPoint c,QRect bounds){
    QRect rc({},size);rc.moveCenter(c);
    rc.moveLeft(qBound(bounds.left(),rc.left(),qMax(bounds.left(),bounds.right()+1-size.width())));
    rc.moveTop(qBound(bounds.top(),rc.top(),qMax(bounds.top(),bounds.bottom()+1-size.height())));
    return rc;
}
QPixmap makeArt(const QImage& src,const Placement& z,QScreen *s){
    auto a=s->availableGeometry();double ratio=s->devicePixelRatio();
    int d=qRound(std::min({2048.,224*z.scale*ratio,std::min(a.width(),a.height())*.70*ratio}));
    QImage out=src.scaled(d,d,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    if(z.angle!=0)out=out.transformed(QTransform().rotate(z.angle),Qt::SmoothTransformation);
    auto pm=QPixmap::fromImage(std::move(out));pm.setDevicePixelRatio(ratio);return pm;
}
class Arrangement:public QDialog {
    QImage src;
    QPixmap image;
    QPoint delta;
    QRect artBox;
    QWidget *bar;
public:
    Placement z;
    Arrangement(const Entry& e):QDialog(nullptr,Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::NoDropShadowWindowHint),
      src(renderBeads(e.work.pattern,e.work.placed,1280,true)),z(e.art){
        setWindowTitle("摆放作品");setAttribute(Qt::WA_TranslucentBackground);setCursor(Qt::OpenHandCursor);
        bar=new QWidget(this);bar->setObjectName("body");bar->setStyleSheet(sheet());bar->setCursor(Qt::ArrowCursor);bar->setAttribute(Qt::WA_StyledBackground);
        auto r=new QHBoxLayout(bar);r->setSpacing(6);r->setContentsMargins(12,9,12,10);
        for(int sign:{-1,1}){
            auto b=button(sign==-1?"−":"+",{},[this,sign]{zoom(sign);});
            b->setToolTip(sign==-1?"缩小":"放大");b->setAccessibleName(b->toolTip());r->addWidget(b);
        }
        r->addWidget(button("转 15°",{},[this]{rotate(15);}));
        auto pin=button("置顶",{},[this]{z.pinned=!z.pinned;});pin->setCheckable(true);pin->setChecked(z.pinned);r->addWidget(pin);
        r->addWidget(button("取消","link",[this]{reject();}));r->addWidget(button("放好","primary",[this]{accept();}));
        bar->adjustSize();bar->setFixedSize(bar->sizeHint());
        auto screen=matching(z.monitor);place(centerFor(screen->availableGeometry(),z));
    }
    void place(QPoint dest){
        auto sc=qApp->screenAt(dest);if(!sc)sc=matching(z.monitor);
        auto bounds=sc->availableGeometry();
        if(image.isNull()||sc->name()!=z.monitor)image=makeArt(src,z,sc);
        auto art=inside(image.deviceIndependentSize().toSize(),dest,bounds);
        auto ctrl=inside(bar->size(),{art.center().x(),art.bottom()+bar->height()/2+12},bounds);
        if(art.intersects(ctrl))ctrl=inside(bar->size(),{art.center().x(),art.top()-bar->height()/2-12},bounds);
        auto frame=art.united(ctrl);
        setGeometry(frame);artBox=art.translated(-frame.topLeft());bar->move(ctrl.topLeft()-frame.topLeft());
        z.monitor=sc->name();z.nx=double(art.center().x()-bounds.x())/bounds.width();z.ny=double(art.center().y()-bounds.y())/bounds.height();
        update();
    }
    QPoint center()const{return pos()+artBox.center();}
    void zoom(int d){z.scale=qBound(.25,z.scale*std::pow(1.12,d),5.);image={};place(center());}
    void rotate(int d){z.angle=std::fmod(z.angle+d,360.);image={};place(center());}
    void paintEvent(QPaintEvent*)override{QPainter p(this);p.drawPixmap(artBox,image);}
    void mousePressEvent(QMouseEvent* e)override{delta=e->globalPosition().toPoint()-center();setCursor(Qt::ClosedHandCursor);}
    void mouseMoveEvent(QMouseEvent* e)override{if(e->buttons()&Qt::LeftButton)place(e->globalPosition().toPoint()-delta);}
    void mouseReleaseEvent(QMouseEvent*)override{setCursor(Qt::OpenHandCursor);}
    void wheelEvent(QWheelEvent* e)override{int y=e->angleDelta().y();if(y)zoom(y>0?1:-1);e->accept();}
    void keyPressEvent(QKeyEvent* e)override{
        if(e->key()==Qt::Key_R)rotate(15);
        else if(e->key()==Qt::Key_Left)place(center()-QPoint(4,0));
        else if(e->key()==Qt::Key_Right)place(center()+QPoint(4,0));
        else if(e->key()==Qt::Key_Up)place(center()-QPoint(0,4));
        else if(e->key()==Qt::Key_Down)place(center()+QPoint(0,4));
        else QDialog::keyPressEvent(e);
    }
};
}
void Studio::updateDisplay(const Entry &e){
    auto& w=e.work;auto& z=e.art;
    delete displays.take(w.id);
    if(!z.visible||w.stage!=Stage::Finished)return;
    auto s=matching(z.monitor);
    auto flags=Qt::Tool|Qt::FramelessWindowHint|Qt::WindowTransparentForInput|Qt::WindowDoesNotAcceptFocus|Qt::NoDropShadowWindowHint;
    if(z.pinned)flags|=Qt::WindowStaysOnTopHint;
    auto x=new QLabel(nullptr,flags);
    x->setAttribute(Qt::WA_TranslucentBackground);x->setAttribute(Qt::WA_ShowWithoutActivating);x->setAttribute(Qt::WA_TransparentForMouseEvents);
#ifdef Q_OS_MACOS
    x->setAttribute(Qt::WA_MacAlwaysShowToolWindow);
#endif
    auto pm=makeArt(renderBeads(w.pattern,w.placed,qBound(128,qRound(224*z.scale*s->devicePixelRatio()),2048),true),z,s);
    x->setPixmap(pm);x->setWindowTitle(w.pattern.name);
    auto a=s->availableGeometry();x->setGeometry(inside(pm.deviceIndependentSize().toSize(),centerFor(a,z),a));
    displays.insert(w.id,x);x->show();
}
void Studio::loadDisplays(){
    qDeleteAll(displays);displays.clear();
    for(auto r:store.list())if(r.visible)updateDisplay(store.get(r.id));
}
void Studio::arrange(Entry &e){
    bool editing=board.isVisible(),bar=dock.isVisible();
    board.hide();dock.hide();if(auto w=displays.value(e.work.id))w->hide();
    Arrangement a(e);
    if(a.exec()==QDialog::Accepted){
        auto copy=e;copy.art=a.z;copy.art.visible=true;
        if(commit(copy))e=copy;
    }
    updateDisplay(e);board.setVisible(editing);dock.setVisible(bar);
}
void Studio::album(QString first){
    int filter=0,page=0;
    QString selected=first;
    for(;;){
        if(!selected.isEmpty()){
            if(detail(selected))return;
            selected.clear();
        }
        auto rows=store.list();int counts[]={int(rows.size()),0,0};
        for(auto &r:rows)++counts[r.stage==Stage::Finished?2:1];
        if(filter)rows.removeIf([&](const Row& r){return (r.stage==Stage::Finished)!=(filter==2);});
        auto screen=QGuiApplication::screenAt(QCursor::pos());
        auto area=(screen?screen:qApp->primaryScreen())->availableGeometry();
        const int columns=area.width()>=576?3:2;
        const int panelWidth=std::clamp(area.width()-36,400,646);
        const int maxRow=area.height()<645?1:2,perPage=maxRow*columns;
        const int byWidth=(panelWidth-44-(columns-1)*10)/columns;
        const int side=std::clamp(std::min(byWidth,(area.height()-231)/maxRow-53),143,194);
        int pages=qMax(1,int(rows.size()+perPage-1)/perPage);page=qBound(0,page,pages-1);
        Panel p("我的作品",panelWidth);auto b=p.body;auto r=row(b,9);QStringList tabs={"全部","制作中","已完成"};
        r->addStretch();
        for(int i=0;i<3;i++){
            auto x=button(tabs.at(i)+QString("  %1").arg(counts[i]),{},[&,i]{page=0;filter=i;p.done(2);});
            x->setCheckable(true);x->setChecked(i==filter);r->addWidget(x);
        }
        r->addStretch();
        if(rows.isEmpty()){
            auto note=label(filter==2?"取下第一件作品后，就能在这里把它摆到桌面。":
              filter==1?"暂时没有正在制作的图纸，可以开始一件新作品。":"相册还是空的，选一张图片开始拼豆吧。","note");
            note->setWordWrap(true);note->setMinimumHeight(125);note->setAlignment(Qt::AlignCenter);b->addWidget(note);
        }else{
            auto g=new QGridLayout;g->setSpacing(10);g->setAlignment(Qt::AlignHCenter);b->addLayout(g);
            for(int i=0;i<perPage&&i+page*perPage<rows.size();i++){
                auto row=rows.at(i+page*perPage);auto e=store.get(row.id);
                if(e.work.id.isEmpty()){g->addWidget(label("作品读取失败","note"),i/columns,i%columns);continue;}
                auto t=tile(e.work,side,[this,&p,id=row.id]{
                    if(deleteWork(id))p.done(2);
                });
                g->addWidget(t,i/columns,i%columns,Qt::AlignCenter);
                connect(t,&QPushButton::clicked,&p,[&,row]{selected=row.id;p.done(2);});
            }
        }
        auto nav=row(b);
        if(pages>1){
            auto prev=button("上一页",{},[&]{--page;p.done(2);});
            prev->setEnabled(page>0);nav->addWidget(prev);nav->addWidget(label(QString("  %1 / %2  ").arg(page+1).arg(pages)));
            auto next=button("下一页",{},[&]{++page;p.done(2);});next->setEnabled(page+1<pages);nav->addWidget(next);
        }else if(!rows.isEmpty())nav->addWidget(label("点击查看详情，悬停可删除","minor"));
        nav->addStretch();
        nav->addWidget(button("＋  新作品",rows.isEmpty()?"primary":"link",[&]{p.done(4);}));
        int a=p.run();
        if(a==4){QTimer::singleShot(0,this,[this]{choose();});return;}
        if(a!=2)return;
    }
}
bool Studio::deleteWork(const QString& id){
    if(!guard())return false;
    const auto entry=store.get(id);
    const auto& w=entry.work;
    if(w.id.isEmpty()){warn("无法打开这件作品，未执行删除。");return false;}
    const auto title=QFontMetrics(qApp->font()).elidedText(w.pattern.name.simplified(),Qt::ElideMiddle,243);
    const auto progress=w.stage==Stage::Finished?QString("已完成，共 %1 颗").arg(w.count()):
        QString("已放 %1 / %2 颗").arg(w.count()).arg(w.goal());
    const auto consequence=entry.art.visible?"图纸、进度和桌面摆件将一并删除。":"将删除这件作品的图纸和进度。";
    if(!confirm("删除这件作品？",QString("《%1》%2。\n\n%3\n删除前会自动备份，累计格数和已解锁工具会保留。")
        .arg(title,progress,consequence),"确认删除",true))return false;
    if(!store.snapshot()){warn("自动备份失败，未删除作品。\n"+store.error);return false;}
    if(!store.remove(id)){warn("无法删除这件作品。\n"+store.error);return false;}
    delete displays.take(id);
    if(cur.work.id==id)bind({});
    return true;
}
bool Studio::detail(QString id){
    // Only a successful seal requests a celebration. Returning from export,
    // desktop placement, or another pass through this dialog never replays it.
    bool showCompletion=!id.isEmpty()&&celebrationId==id;
    if(showCompletion)celebrationId.clear();
    auto e=store.get(id);
    if(e.work.id.isEmpty()){warn("无法打开这件作品，原数据已保留。");return false;}
    const auto& w=e.work;
    const bool done=w.stage==Stage::Finished;
    for(;;){
        const bool justFinished=done&&showCompletion;
        showCompletion=false;
        Panel p(justFinished?"作品已完成":done?"作品欣赏":"制作进度",530);auto b=p.body;
        auto screen=QGuiApplication::screenAt(QCursor::pos());
        const int available=(screen?screen:qApp->primaryScreen())->availableGeometry().height();
        const int side=std::clamp(available-250,136,388);
        auto photo=artWell(w,side,false,justFinished&&!board.reduced);
        if(justFinished&&board.reduced)photo->setObjectName("completedStatic");
        photo->setFixedHeight(side);b->addWidget(photo);
        QFont title=p.font();title.setPixelSize(15);title.setWeight(QFont::DemiBold);
        auto name=label(QFontMetrics(title).elidedText(w.pattern.name,Qt::ElideMiddle,qMin(437,p.width()-76)),"head");
        name->setToolTip(w.pattern.name);name->setAlignment(Qt::AlignCenter);b->addWidget(name);
        auto note=label(QString("%1 × %2 格    ·    %3").arg(w.pattern.w).arg(w.pattern.h)
            .arg(done?QString("共 %1 颗").arg(w.count()):QString("已放 %1 / %2 颗").arg(w.count()).arg(w.goal())),"minor");
        note->setAlignment(Qt::AlignCenter);b->addWidget(note);
        auto r=row(b,6);
        r->addWidget(button("返回相册","link",[&]{p.reject();}));
        auto more=button("更多","link");r->addWidget(more);
        QMenu menu;menu.setStyleSheet(sheet());
        if(done&&e.art.visible)menu.addAction("收回摆件",&p,[&]{p.done(4);});
        menu.addAction("重新制作原件…",&p,[&]{p.done(5);});
        menu.addAction("删除这件作品…",&p,[&]{p.done(6);});
        connect(more,&QPushButton::clicked,&p,[&]{menu.exec(more->mapToGlobal(QPoint(0,more->height())));});
        r->addStretch();
        if(done)r->addWidget(button("导出 PNG",{},[&]{p.done(7);}));
        r->addWidget(button("再拼一份",{},[&]{p.done(3);}));
        r->addWidget(button(done?(e.art.visible?"调整摆放":"摆到桌面"):"继续制作","primary",[&]{p.accept();}));
        int choice=p.run();if(choice==0)return false;
        if(choice==1){
            if(!done){if(id!=cur.work.id)bind(e);else mode(false);return true;}
            arrange(e);continue;
        }
        if(choice==3){if(create(w.pattern))return true;continue;}
        if(choice==4){Entry copy=e;copy.art.visible=false;if(commit(copy)){e=copy;updateDisplay(e);}continue;}
        if(choice==7){
            QString file=QFileDialog::getSaveFileName(nullptr,"导出透明成品",QDir::homePath()+"/拼豆作品.png","PNG 图片 (*.png)");
            if(file.isEmpty())continue;
            if(!file.endsWith(".png",Qt::CaseInsensitive)){warn("请使用 .png 文件后缀。");continue;}
            QSaveFile out(file);
            if(!out.open(QIODevice::WriteOnly)||!renderBeads(w.pattern,w.placed,qBound(512,qMax(w.pattern.w,w.pattern.h)*24,4096),true).save(&out,"PNG")||!out.commit())warn("图片导出失败，请检查文件夹权限和可用空间。");
            else tip("已保存透明 PNG");continue;
        }
        if(choice==6){
            if(deleteWork(id))return false;
            continue;
        }
        if(choice!=5)continue;
        // Keep the consequence visible even if an imported name spans several
        // lines. The detail view still exposes the full name as a tooltip.
        const auto shortName=QFontMetrics(p.font()).elidedText(w.pattern.name.simplified(),Qt::ElideMiddle,200);
        if(!confirm("重新制作原件？",
            QString("《%1》已放 %2 颗。\n\n将清空原件上的豆子、熨烫和展示状态。\n\n累计进度会保留，操作前会自动备份。\n想保留原件，请取消并选「再拼一份」。")
            .arg(shortName,QString::number(w.count())),"清空并重做",true))continue;
        if(!store.snapshot()){warn("保护备份失败，操作已取消。\n"+store.error);continue;}
        Entry copy=e;copy.art={};copy.work=newWork(w.pattern);copy.work.id=id;copy.work.credited=w.credited;
        if(commit(copy)){updateDisplay(copy);bind(copy);return true;}
    }
}
