#include "app.h"
#include "strawberry.h"
#include "cookie_sample.h"

namespace {
void cardShadow(QPainter& p,QRectF r,double radius,double scale){
    if(r.isEmpty())return;
    p.save();p.setPen(Qt::NoPen);
    const auto ground=r.translated(14*scale,19*scale);
    for(int i=18;i>=0;i--){
        const auto s=i*1.7*scale;
        p.setBrush(QColor(47,35,15,qRound(13*std::exp(-i*i/96.))));
        p.drawRoundedRect(ground.adjusted(-s,-s,s,s),radius+s,radius+s);
    }
    for(int i=7;i>=0;i--){
        const auto s=i*scale;
        p.setBrush(QColor(39,27,8,11-i));
        p.drawRoundedRect(r.translated(scale*3,scale*7).adjusted(-s,-s,s,s),radius+s,radius+s);
    }
    p.restore();
}

class ImportCard final: public QAbstractButton {
    QImage model;
public:
    explicit ImportCard(QWidget* parent,int height,const Work& sample)
        :QAbstractButton(parent),model(renderBeads(sample.pattern,sample.placed,680,false)){
        setObjectName("choosePhoto");
        setAccessibleName("用自己的图片");
        setAccessibleDescription("导入一张图片，也可拖入图片或按粘贴快捷键");
        setFocusPolicy(Qt::StrongFocus);setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setFixedHeight(height);
    }
protected:
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const double w=width(),h=height();
        const bool small=w<530||h<115;
        const double left=small?17:30;
        const auto bounds=QRectF(rect()).adjusted(.75,.75,-.75,-.75);
        QPainterPath edge;edge.addRoundedRect(bounds,16,16);
        p.setClipPath(edge);
        QLinearGradient wash(bounds.topLeft(),bounds.bottomRight());
        wash.setColorAt(0,QColor("#f0f7f0"));
        wash.setColorAt(1,QColor("#d6e9df"));
        p.fillRect(rect(),wash);
        const auto k=std::min(w/900.,h/178.);
        auto center=QPointF(w*.82,h*.5);
        const QSizeF art(h*.91*model.width()/model.height(),h*.91);
        QRectF paper(QPointF(),art);paper.moveCenter(center);
        p.save();p.translate(center);p.rotate(-8);p.translate(-center);
        cardShadow(p,paper,10, .44*k);
        p.drawImage(paper,model);
        p.restore();
        p.setClipping(false);
        p.setPen(QPen(hasFocus()?QColor("#54877c"):QColor(120,149,143,109),1.2));
        p.setBrush(Qt::NoBrush);p.drawRoundedRect(bounds,16,16);
        QFont f=font();f.setPixelSize(small?18:26);f.setWeight(QFont::Bold);
        p.setFont(f);p.setPen(QColor("#284e47"));
        p.drawText(QRectF(left,small?8:h*.12,w-2*left,small?26:37),Qt::AlignVCenter,"从图片创作");
        const auto shortcut=QKeySequence(QKeySequence::Paste).toString(QKeySequence::NativeText);
        f.setPixelSize(13);f.setWeight(QFont::Normal);p.setFont(f);p.setPen(QColor("#4e6863"));
        if(!small)p.drawText(QRectF(left,h*.12+41,w-left,20),Qt::AlignVCenter,
                           QString("拖入图片或按 %1 粘贴").arg(shortcut));
        const QRectF action(left,h-(small?43:52)+(isDown()?1.5:0),small?100:120,small?32:37);
        p.setPen(Qt::NoPen);p.setBrush(QColor(53,81,71,65));p.drawRoundedRect(action.translated(1,3),11,11);
        QLinearGradient face(action.topLeft(),action.bottomLeft());
        face.setColorAt(0,QColor("#74a498"));face.setColorAt(.14,QColor("#538579"));
        face.setColorAt(1,underMouse()?QColor("#214c42"):QColor("#325f56"));
        p.setPen(QPen(QColor("#386b5f"),1));p.setBrush(face);p.drawRoundedRect(action,11,11);
        f.setPixelSize(small?13:14);f.setWeight(QFont::DemiBold);p.setFont(f);
        p.setPen(Qt::white);p.drawText(action.adjusted(16,0,0,0),Qt::AlignCenter,"选择图片");
        p.save();p.translate(action.x()+(small?17:22),action.center().y());
        p.setBrush(Qt::NoBrush);p.setPen(QPen(Qt::white,1.7,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawLine(QPointF(0,2),QPointF(0,-7));p.drawPolyline(QPolygonF{{-4,-3},{0,-7},{4,-3}});
        p.drawPolyline(QPolygonF{{-6,2},{-6,6},{6,6},{6,2}});p.restore();
    }
};

// Cards display only live, indexed chart data. No gallery images are loaded.
class DesignTile final : public QPushButton {
    Pattern pattern;
    QImage grid,beads,finished;
    QString title,info;
    QColor paper;
    bool painting;
    int mode=0;
public:
    void display(int view){mode=view;update();}
    DesignTile(const Pattern &sample,int index,bool museum,int width,int height):
        pattern(sample),grid(sample.w,sample.h,QImage::Format_ARGB32_Premultiplied),
        title(sample.name),painting(museum){
        setObjectName("designTile");
        setStyleSheet(QString("QPushButton#designTile {min-height:%1px;max-height:%1px;border:0;padding:0;}").arg(height));
        setFixedSize(width,height);setAccessibleName(title);
        setCursor(Qt::PointingHandCursor);setAutoDefault(false);setFocusPolicy(Qt::StrongFocus);
        static const QColor papers[]={"#e2edef","#f3e7dc","#e0ebe7","#efe9e3","#f7ecd8",
                                     "#e0e9ed","#f4eadc","#ebe4d9","#eee6ed","#e2eee8"};
        paper=papers[index%10];
        grid.fill(Qt::transparent);
        int count=0;QSet<int> colors;
        for(int y=0;y<sample.h;++y)for(int x=0;x<sample.w;++x){
            const int id=sample.target[y*sample.w+x];
            if(id){grid.setPixel(x,y,sample.palette[id].rgb());colors.insert(id);++count;}
        }
        info=QString("%1 颗   ·   %2 色").arg(count).arg(colors.size());
        setAccessibleDescription(info);
        setToolTip(QString("%1   %2 × %3 格\n%4").arg(title).arg(sample.w).arg(sample.h).arg(info));
    }
protected:
    void enterEvent(QEnterEvent* ev)override{QPushButton::enterEvent(ev);update();}
    void leaveEvent(QEvent* ev)override{QPushButton::leaveEvent(ev);update();}
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const bool hot=underMouse()||hasFocus();
        const int side=std::max(width(),height())*3;
        if(mode||hot){
            if(finished.isNull())finished=renderBeads(pattern,{},side,true)
                .scaled(width()*2,height()*2,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        }else if(!painting&&beads.isNull())beads=renderLooseBeads(pattern,{},side,true);
        const QRectF art(1,1,width()-2,height()-54);
        p.save();QPainterPath clip;clip.addRoundedRect(art,12,12);p.setClipPath(clip);
        const auto& src=mode||hot?finished:painting?grid:beads;
        QLinearGradient tint(art.topLeft(),art.bottomRight());
        tint.setColorAt(0,paper.lighter(105));tint.setColorAt(1,paper);
        p.fillRect(art,tint);
        QSizeF size=src.size();
        size.scale(art.size()*(hot?.94:.90),Qt::KeepAspectRatio);
        QRectF to(QPointF(),size);to.moveCenter(art.center());
        p.setRenderHint(QPainter::SmoothPixmapTransform,!painting||hot||mode);
        if(painting)cardShadow(p,to,0,.24);
        p.drawImage(to,src);p.restore();
        if(hot){
            p.setPen(QPen(QColor("#589888"),1.6));p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(art,12,12);
        }
        QFont f=font();f.setPixelSize(width()<134?13:14);f.setWeight(QFont::DemiBold);
        p.setFont(f);p.setPen(hot?QColor("#346c5e"):QColor("#46352c"));
        p.drawText(QRectF(2,height()-47,width()-4,22),Qt::AlignVCenter,
            p.fontMetrics().elidedText(title,Qt::ElideRight,width()-5));
        f.setPixelSize(width()<134?11:12);f.setWeight(QFont::Normal);
        p.setFont(f);p.setPen(QColor("#73654f"));
        p.drawText(QRectF(2,height()-24,width()-4,19),Qt::AlignVCenter,info);
    }
};

class DropHint final : public QWidget {
public:
    explicit DropHint(QWidget *parent):QWidget(parent){
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setObjectName("imageDropHint");
        hide();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto rim=QRectF(rect()).adjusted(9,9,-9,-10);
        p.setBrush(QColor(233,246,238,226));p.setPen(QPen(QColor("#37776d"),2.0,Qt::DashLine));
        p.drawRoundedRect(rim,17,17);
        p.setPen(QColor("#28544c"));
        QFont f=font();f.setBold(true);f.setPixelSize(width()<210?13:17);p.setFont(f);
        p.drawText(rim.adjusted(5,2,-5,-2),Qt::AlignCenter|Qt::TextWordWrap,
            width()<210||height()<110?"松开预览":"松开预览新作品\n当前作品会保留");
    }
};

struct Transfer {
    QString path;
    QImage image;
    QString error;
};
Transfer readTransfer(const QMimeData &m){
    Transfer input;
    if(m.hasUrls()){
        const auto urls=m.urls();
        if(urls.size()==1&&urls.first().isLocalFile())input.path=urls.first().toLocalFile();
        else if(urls.size()!=1||!m.hasImage())input.error="请一次导入一张本机 PNG 或 JPEG 图片。";
    }
    if(input.error.isEmpty()&&input.path.isEmpty()){
        if(m.hasImage())input.image=qvariant_cast<QImage>(m.imageData());
        if(input.image.isNull())input.error="没有可用的图片，请复制图片或截图后再粘贴。";
    }
    return input;
}

// Keep native drag and clipboard lifetimes out of the modal preview. Copy only
// the selected payload, then start the dialog after the drop event has returned.
class PictureReceiver final : public QObject {
    QWidget *window;
    DropHint *overlay=nullptr;
    bool pending=false;
    std::function<bool()> enabled;
    std::function<void(const Transfer&)> open;
public:
    PictureReceiver(QWidget *w,bool drop,std::function<bool()> allowed,
                    std::function<void(const Transfer&)> receive)
        :QObject(w),window(w),enabled(std::move(allowed)),open(std::move(receive)){
        if(drop){
            w->setAcceptDrops(true);
            overlay=new DropHint(w);
            w->installEventFilter(this);
        }
        auto paste=new QShortcut(QKeySequence::Paste,w);
        paste->setAutoRepeat(false);
        connect(paste,&QShortcut::activated,this,[this]{
            if(pending||!enabled())return;
            if(auto data=QApplication::clipboard()->mimeData())queue(*data);
        });
    }
private:
    void queue(const QMimeData &data){
        Transfer input=readTransfer(data);
        pending=true;
        QTimer::singleShot(0,this,[this,input]{
            pending=false;
            if(!window->isVisible()||!enabled())return;
            if(!input.error.isEmpty()){
                QToolTip::showText(window->mapToGlobal(window->rect().center()),input.error,window,{},3000);
                return;
            }
            open(input);
        });
    }
    bool eventFilter(QObject*,QEvent *ev)override{
        switch(ev->type()){
        case QEvent::DragEnter:
        case QEvent::DragMove:
        case QEvent::Drop:{
            auto e=static_cast<QDropEvent*>(ev);
            const bool dropped=ev->type()==QEvent::Drop;
            const QMimeData *data=e->mimeData();
            if(pending||!enabled()||!data||!(e->possibleActions()&Qt::CopyAction)||
                    (!data->hasUrls()&&!data->hasImage())){
                overlay->hide();e->ignore();return true;
            }
            // Never allow a drag from Explorer to move the original picture.
            e->setDropAction(Qt::CopyAction);e->accept();
            if(dropped){overlay->hide();queue(*data);}
            else if(!overlay->isVisible()){
                overlay->setGeometry(window->rect());overlay->raise();overlay->show();
            }
            return true;
        }
        case QEvent::DragLeave:case QEvent::Hide:overlay->hide();break;
        default:break;
        }
        return false;
    }
};
} // namespace

void Studio::enableImages(QWidget *window,QDialog *chooser){
    auto allowed=[this,chooser]{
        if(importing||closing||failed||qApp->activePopupWidget())return false;
        if(chooser)return qApp->activeModalWidget()==chooser;
        return !showOnly&&!dock.collapsed()&&!qApp->activeModalWidget()&&(!active()||board.canImport());
    };
    new PictureReceiver(window,window!=&dock,allowed,[this,chooser](const Transfer &input){
        QScopedValueRollback<bool> busy(importing,true);
        auto submit=[this](const Pattern &pattern){return create(pattern);};
        QWidget *parent=chooser?static_cast<QWidget*>(chooser):active()?&board:static_cast<QWidget*>(&dock);
        auto result=input.path.isEmpty()?pattern_processing::previewImage(parent,input.image,submit)
                                        :pattern_processing::previewImage(parent,input.path,submit);
        if(result&&chooser)chooser->accept();
    });
}

void Studio::choose(){
    using namespace ui;
    auto screen=QGuiApplication::screenAt(QCursor::pos());
    const auto area=(screen?screen:qApp->primaryScreen())->availableGeometry();
    const int wide=qMin(998,area.width()-24);
    const int cols=wide>=790?5:wide>=590?4:wide>=480?3:2;
    const int gap=wide<580?10:16;
    const int side=(wide-50-gap*(cols-1))/cols;
    const int rows=area.height()>=655?2:1;
    const int hero=area.height()<530?90:area.height()<690?125:area.height()<810?146:175;
    const int tileHeight=qBound(132,(area.height()-hero-207-12*(rows-1))/rows,
                                qMin(212,side+34));
    Panel p("赛博拼豆",wide);
    enableImages(&p,&p);
    auto *head=p.body->itemAt(0)->layout();
    auto *library=button("我的作品","library",[&]{p.done(3);});
    library->setCursor(Qt::PointingHandCursor);
    if(auto *bar=qobject_cast<QHBoxLayout*>(head)){
        auto cookie=button(wide<525?"示例":"姜饼人示例","link",[&]{
            if(importing)return;
            QScopedValueRollback<bool> busy(importing,true);
            auto ready=pattern_processing::previewImage(&p,cookieSample(),
                [this](const Pattern& input){
                    auto design=input;if(design.name=="我的拼豆")design.name="姜饼人";
                    return create(design);
                });
            if(ready)p.accept();
        });
        cookie->setObjectName("cookieDemo");
        cookie->setToolTip("用代码绘制的姜饼人原稿体验左右对比，可调整后开始制作");
        bar->insertWidget(bar->count()-1,cookie);
        bar->insertWidget(bar->count()-1,library);
    }
    const auto museum=museumPatterns();
    auto milk=milkStudio();
    auto card=new ImportCard(&p,hero,milk);
    auto demo=button(wide<515?"试拼":"试拼草莓牛奶","milkDemo",[&]{
        if(create(milk.pattern,&milk))p.accept();
    });
    demo->setToolTip("另存为半成品，从草莓下方继续试拼。已放的豆子不计入解锁进度。");
    demo->setAccessibleName("试拼草莓牛奶");
    demo->setParent(card);
    demo->setFixedSize(wide<515?65:125,hero<115?32:37);
    demo->move(wide<554||hero<115?126:164,hero-(hero<115?43:52));
    p.body->addWidget(card);
    connect(card,&QAbstractButton::clicked,&p,[&]{
        if(importing)return;
        QScopedValueRollback<bool> busy(importing,true);
        if(importPattern(&p,[this](const Pattern &pat){return create(pat);}))p.accept();
    });

    auto header=row(p.body,wide<500?8:18);
    auto group=new QButtonGroup(&p);
    auto museumTab=button("名画精选","category");
    auto pixelsTab=button("像素小品","category");
    for(auto tab:{pixelsTab,museumTab}){
        tab->setCheckable(true);group->addButton(tab);header->addWidget(tab);
    }
    pixelsTab->setChecked(true);
    header->addStretch();
    auto pages=new QStackedWidget;
    pages->setObjectName("starterGallery");
    QVector<DesignTile*> museumCards;
    const int perPage=cols*rows;
    const auto addCollection=[&](const QVector<Pattern>& samples,bool fineArt){
        for(int first=0;first<samples.size();first+=perPage){
            auto page=new QWidget;
            auto gallery=new QGridLayout(page);
            gallery->setContentsMargins(0,0,0,0);
            gallery->setSpacing(gap);
            for(int col=0;col<cols;++col)gallery->setColumnMinimumWidth(col,side);
            for(int line=0;line<rows;++line)gallery->setRowMinimumHeight(line,tileHeight);
            for(int i=0;i<perPage&&first+i<samples.size();++i){
                const auto sample=samples[first+i];
                auto t=new DesignTile(sample,first+i,fineArt,side,tileHeight);
                if(fineArt)museumCards.append(t);
                connect(t,&QPushButton::clicked,&p,[&,sample]{if(create(sample))p.accept();});
                gallery->addWidget(t,i/cols,i%cols,Qt::AlignCenter);
            }
            pages->addWidget(page);
        }
    };
    addCollection(museum,true);
    const int boundary=pages->count();
    addCollection(builtins(),false);
    pages->setCurrentIndex(boundary);
    auto mode=new QPushButton;
    mode->setObjectName("galleryView");
    mode->setAutoDefault(false);
    mode->setCursor(Qt::PointingHandCursor);
    mode->setAccessibleName("切换色块和成品展示");
    mode->setToolTip("切换完整色块图和熨烫后成品。点击作品开始制作。");
    const auto names=wide<540?QStringList{"色块","成品"}:QStringList{"色块预览","成品效果"};
    QPixmap swap(32,32);swap.setDevicePixelRatio(2);swap.fill(Qt::transparent);
    QPainter lines(&swap);lines.setRenderHint(QPainter::Antialiasing);
    lines.setPen(QPen(QColor("#366154"),1.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    lines.drawPolyline(QPolygonF{{2,5},{13,5},{10,2}});
    lines.drawPolyline(QPolygonF{{14,11},{3,11},{6,14}});
    lines.end();
    mode->setIcon(swap);
    if(wide<540)mode->setStyleSheet("QPushButton#galleryView{padding:4px 6px;}");
    auto changeView=[mode,museumCards,names,view=0]()mutable{
        view=(view+1)%2;
        for(auto t:museumCards)t->display(view);
        mode->setText(names.at(view));
    };
    mode->setText(names.first());
    connect(mode,&QPushButton::clicked,&p,changeView);
    connect(museumTab,&QPushButton::toggled,mode,&QPushButton::setVisible);
    header->addWidget(mode);
    mode->hide();
    auto prev=button("‹","pager",[pages]{pages->setCurrentIndex(pages->currentIndex()-1);});
    auto next=button("›","pager",[pages]{pages->setCurrentIndex(pages->currentIndex()+1);});
    prev->setAccessibleName("上一页");next->setAccessibleName("下一页");
    auto number=label({},"minor");
    prev->setFixedSize(29,29);next->setFixedSize(29,29);
    if(boundary>1||pages->count()-boundary>1){
        auto pager=new QHBoxLayout;pager->setSpacing(8);
        pager->addWidget(prev);pager->addWidget(number);pager->addWidget(next);
        header->addLayout(pager);
    }else{
        for(QWidget *ctrl:QList<QWidget*>{prev,next,number})ctrl->setParent(&p);
        prev->hide();next->hide();number->hide();
    }
    const auto sync=[=](int index){
        const int start=index<boundary?0:boundary;
        const int end=index<boundary?boundary:pages->count();
        number->setText(QString("%1 / %2").arg(index-start+1).arg(end-start));
        prev->setEnabled(index>start);next->setEnabled(index+1<end);
    };
    connect(museumTab,&QPushButton::clicked,&p,[pages]{pages->setCurrentIndex(0);});
    connect(pixelsTab,&QPushButton::clicked,&p,[pages,boundary]{pages->setCurrentIndex(boundary);});
    connect(pages,&QStackedWidget::currentChanged,&p,sync);sync(boundary);
    p.body->addWidget(pages);
    if(p.run()==3)album();
}
