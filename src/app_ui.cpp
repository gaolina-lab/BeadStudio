#include "app.h"
#include "studio_theme.h"
#include <cmath>

namespace ui {
QString sheet(){return StudioTheme::sheet();}

static QRect workArea(){
    auto screen=QGuiApplication::screenAt(QCursor::pos());
    return (screen?screen:qApp->primaryScreen())->availableGeometry();
}

Panel::Panel(QString title,int width):QDialog(nullptr,Qt::Dialog|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint){
    if(auto *active=QApplication::activeWindow();active&&active->windowFlags().testFlag(Qt::WindowStaysOnTopHint))
        setWindowFlag(Qt::WindowStaysOnTopHint,true);
    setWindowTitle(title);setObjectName("sheet");
    setAttribute(Qt::WA_TranslucentBackground);
    const auto area=workArea();
    const bool compact=area.height()<605||area.width()<540;
    auto style=sheet();
    if(area.width()<505)style+=QStringLiteral(R"(
        QPushButton { font-size:13px; padding-left:5px; padding-right:5px; }
        QPushButton#tile { padding-left:0; padding-right:0; }
        QLabel#title { font-size:18px; }
        QLabel#minor { font-size:12px; }
    )");
    setStyleSheet(style);setFixedWidth(qMin(width+24,area.width()));
    auto outer=new QVBoxLayout(this);outer->setContentsMargins(12,10,12,17);
    auto pane=new QWidget;pane->setObjectName("panelInterior");outer->addWidget(pane);
    body=new QVBoxLayout(pane);
    if(area.height()<448){body->setContentsMargins(14,9,14,10);body->setSpacing(5);}
    else if(compact){body->setContentsMargins(14,11,14,12);body->setSpacing(7);}
    else {body->setContentsMargins(22,18,22,22);body->setSpacing(13);}
    auto head=row(body,10);
    auto mark=label({});
    const int size=compact?25:34;
    auto icon=flowerIcon(size*2);icon.setDevicePixelRatio(2);
    mark->setPixmap(icon);head->addWidget(mark);
    head->addWidget(label(title,"title"),1);
    auto x=button("×","close",[this]{reject();});x->setFixedSize(30,30);x->setAccessibleName("关闭");x->setFocusPolicy(Qt::ClickFocus);head->addWidget(x);
}
int Panel::run(){
    ensurePolished();adjustSize();
    const auto a=workArea();
    // Keep the heading and action row visible on a small logical desktop.
    // Only the middle section scrolls, including long warnings and filenames.
    if(height()>a.height()&&body->count()>2){
        auto content=new QWidget;
        auto column=new QVBoxLayout(content);
        column->setContentsMargins(0,0,4,0);column->setSpacing(body->spacing());
        while(body->count()>2){
            auto item=body->takeAt(1);
            if(auto child=item->layout())column->addLayout(child);
            else if(auto w=item->widget()){column->addWidget(w);delete item;}
            else column->addItem(item);
        }
        auto area=new QScrollArea;
        area->setFrameShape(QFrame::NoFrame);
        area->setStyleSheet("QScrollArea {background:transparent; border:0;}");
        area->viewport()->setAutoFillBackground(false);
        area->setWidget(content);content->setAutoFillBackground(false);
        area->setWidgetResizable(true);
        body->insertWidget(1,area,1);
        setFixedHeight(a.height());
    }
    move(a.center()-rect().center());return exec();
}
void Panel::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    const QRectF shell=QRectF(rect()).adjusted(12.5,10.5,-12.5,-17.5);
    p.setPen(Qt::NoPen);
    for(int i=9;i>=1;--i){
        p.setBrush(QColor(67,50,23,3+(10-i)*1.12));
        p.drawRoundedRect(shell.translated(2,5).adjusted(-i,-i,i,i),19+i,19+i);
    }
    p.setBrush(QColor("#c8ac82"));p.drawRoundedRect(shell.translated(0,2),20,20);
    QLinearGradient paper(shell.topLeft(),shell.bottomRight());
    paper.setStops({{0,QColor("#fffdf7")},{.56,QColor("#fff9ef")},{1,QColor("#f5eddb")}});
    p.setPen(QPen(QColor("#dbc7a9"),1));p.setBrush(paper);p.drawRoundedRect(shell,20,20);
    p.setPen(QPen(QColor(255,255,255,211),2));p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(shell.adjusted(2,2,-2,-2),18,18);
}

namespace {
QColor backing(const Pattern& pattern){
    if(pattern.name=="暮海灯塔"||pattern.name=="樱映富士")return QColor("#d9e6ef");
    if(pattern.name=="黄油可颂"||pattern.name=="蓝闪蝶")return QColor("#e3ead6");
    if(pattern.name=="托斯卡纳邮票"||pattern.name=="日照金山")return QColor("#f3dcd6");
    if(pattern.name=="蔷薇珍珠贝"||pattern.name=="千里青绿")return QColor("#e5e2f3");
    if(pattern.name=="窑烤披萨")return QColor("#f8e4c5");
    if(pattern.name=="星翼玄猫")return QColor("#e2dbed");
    if(pattern.name=="草莓牛奶")return QColor("#fae6dc");
    if(pattern.name=="雏菊")return QColor("#deebdc");
    if(pattern.name=="月亮与星星")return QColor("#e6e7f7");
    static const QColor tones[]={"#fae6dc","#deebdc","#e6e7f7","#d9e9ed","#f4e0e5"};
    return tones[qHash(pattern.name,0)%std::size(tones)];
}

// A single reusable inset for sample tiles, album entries and full-size artwork.
// Its lighting never touches the pattern or the transparent PNG used for export.
class ArtWell final : public QWidget {
    QImage picture,shadow;
    QColor tint;
    bool pending;
    double phase=-1;
    void showEvent(QShowEvent* event) override{
        QWidget::showEvent(event);
        if(!pending)return;
        pending=false;
        auto animation=new QVariantAnimation(this);
        animation->setDuration(1050);
        animation->setStartValue(0.);animation->setEndValue(1.);
        connect(animation,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){
            phase=v.toDouble();update();
        });
        connect(animation,&QVariantAnimation::finished,this,[this]{phase=-1;update();});
        animation->start(QAbstractAnimation::DeleteWhenStopped);
    }
    void glints(QPainter& p,const QRectF& image){
        // Sweep only the visible plastic, never the empty holes or backing.
        QImage shine=picture;
        QPainter mask(&shine);
        mask.setCompositionMode(QPainter::CompositionMode_SourceIn);
        const double x=phase*1.88-.44;
        QLinearGradient l(0,0,shine.width(),shine.height()*.35);
        for(int i=-1;i<=1;i++){
            const double pos=x+.145*i;
            if(pos>=0&&pos<=1)l.setColorAt(pos,QColor(255,248,200,i==0?166:0));
        }
        l.setColorAt(0,Qt::transparent);l.setColorAt(1,Qt::transparent);
        mask.fillRect(shine.rect(),l);mask.end();
        p.drawImage(image,shine);

        constexpr double pi=3.141592653589793;
        p.setPen(Qt::NoPen);
        for(int i=0;i<12;i++){
            const double u=(phase-(i%4)*.062-.06)/.67;
            if(u<=0||u>=1)continue;
            const double a=(i+.35)*pi/6, strength=std::sin(pi*u);
            auto center=image.center()+QPointF(std::cos(a)*(image.width()*.43+u*11),std::sin(a)*(image.height()*.43+u*11));
            const double r=(i%2?12:8)*strength;
            QRadialGradient halo(center,r*1.7);
            halo.setColorAt(0,QColor(255,250,175,230));halo.setColorAt(1,QColor(255,184,60,0));
            p.setBrush(halo);p.drawEllipse(center,r*1.7,r*1.7);
            QPainterPath star;
            star.moveTo(0,-r);
            for(int k=0;k<4;k++){
                const double angle=k*pi*.5;
                star.quadTo(.1*r*(std::cos(angle)+std::sin(angle)),.1*r*(std::sin(angle)-std::cos(angle)),r*std::cos(angle),r*std::sin(angle));
            }
            p.fillPath(star.translated(center),QColor(255,255,242,qRound(255*strength)));
        }
    }
    void paintEvent(QPaintEvent*) override{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QRectF area=QRectF(rect()).adjusted(.5,.5,-.5,-1.5);
        p.setPen(Qt::NoPen);
        p.setBrush(tint.lighter(103));
        p.drawRoundedRect(area,9,9);
        if(picture.isNull())return;
        QSizeF size=picture.size();
        size.scale(area.size()*.855,Qt::KeepAspectRatio);
        QRectF image(QPointF(),size);image.moveCenter(area.center()-QPointF(0,2));
        if(!shadow.isNull()){
            const double dx=image.width()*2/(shadow.width()-4),dy=image.height()*2/(shadow.height()-4);
            p.drawImage(image.adjusted(-dx,-dy,dx,dy).translated(2.5,4.5),shadow);
        }
        p.drawImage(image,picture);
        if(phase>=0)glints(p,image);
    }
public:
    ArtWell(const Work& w,int side,bool sample,bool celebrate)
        : picture(renderBeads(w.pattern,sample?QByteArray():w.placed,side*2,sample||w.stage==Stage::Finished)),
          tint(backing(w.pattern)),pending(celebrate){
        setObjectName(celebrate?"celebration":"artwork");
        setAccessibleName(w.pattern.name);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setMinimumHeight(48);
        if(picture.isNull())return;
        // Cache a softened alpha silhouette. An empty border prevents a hard
        // cutoff when a finished pattern touches the edge of its image.
        auto small=picture.scaled(side/2,side/2,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        if(small.isNull())return;
        shadow=QImage(small.size()+QSize(4,4),QImage::Format_ARGB32_Premultiplied);
        shadow.fill(Qt::transparent);
        QPainter blur(&shadow);blur.setCompositionMode(QPainter::CompositionMode_Plus);
        blur.setOpacity(1./9.);
        for(int y=1;y<=3;++y)for(int x=1;x<=3;++x)blur.drawImage(x,y,small);
        blur.setOpacity(1.);blur.setCompositionMode(QPainter::CompositionMode_SourceIn);
        blur.fillRect(shadow.rect(),QColor(88,45,20,74));
    }
};
}
QWidget* artWell(const Work& work,int side,bool sample,bool celebrate){
    return new ArtWell(work,side,sample,celebrate);
}
namespace {
// The artwork passes mouse events through to the card. Its action must be
// a sibling above the artwork, outside the layout, to keep the grid still.
class AlbumDeleteButton final : public QPushButton {
    QWidget *preview;
    bool hovering=false,keyboardFocus=false;
    void reposition(){
        const auto box=preview->geometry();
        move(box.left()+5,box.bottom()-height()-5);
    }
    void sync(){
        setVisible(hovering||hasFocus()||keyboardFocus);
    }
    bool eventFilter(QObject *watched,QEvent *event)override{
        if(watched==preview){
            if(event->type()==QEvent::Resize||event->type()==QEvent::Move)reposition();
        }else if(watched==parentWidget()){
            switch(event->type()){
            case QEvent::Enter:hovering=true;sync();break;
            case QEvent::Leave:hovering=false;keyboardFocus=false;sync();break;
            case QEvent::FocusIn:
                keyboardFocus=static_cast<QFocusEvent*>(event)->reason()==Qt::TabFocusReason||
                              static_cast<QFocusEvent*>(event)->reason()==Qt::BacktabFocusReason;
                sync();
                break;
            case QEvent::FocusOut:
                keyboardFocus=false;
                QTimer::singleShot(0,this,[this]{sync();});
                break;
            default:break;
            }
        }
        return false;
    }
    void focusOutEvent(QFocusEvent *event)override{
        QPushButton::focusOutEvent(event);
        QTimer::singleShot(0,this,[this]{sync();});
    }
public:
    AlbumDeleteButton(QPushButton *card,QWidget *art):QPushButton("删除",card),preview(art){
        setObjectName("deleteWork");
        setAutoDefault(false);setFocusPolicy(Qt::TabFocus);
        setCursor(Qt::PointingHandCursor);
        setAccessibleName(QString("删除《%1》").arg(card->accessibleName()));
        setToolTip(accessibleName());
        setFixedSize(66,30);
        QPixmap glyph(48,48);glyph.fill(Qt::transparent);glyph.setDevicePixelRatio(3);
        QPainter p(&glyph);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#ac3935"),1.45,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawLine(QPointF(1.8,4.1),QPointF(14.2,4.1));
        p.drawPolyline(QPolygonF{{5.6,4.1},{6,1.9},{10,1.9},{10.4,4.1}});
        p.drawPolyline(QPolygonF{{3.3,4.4},{4.1,14},{11.9,14},{12.7,4.4}});
        for(double x:{6.5,9.5})p.drawLine(QPointF(x,6.9),QPointF(x,11.3));
        p.end();setIcon(glyph);setIconSize({16,16});
        card->installEventFilter(this);preview->installEventFilter(this);
        reposition();hide();
    }
};
}
QPushButton* tile(const Work& w,int side,std::function<void()> remove){
    auto b=button({},"tile");b->setFixedWidth(side);
    // Qt applies the global QPushButton minimum on polish, after setFixedSize.
    // The local rule keeps the display well tall even when the layout shrinks.
    const int tileHeight=side+48;
    b->setStyleSheet(QString("QPushButton#tile{min-height:%1px;max-height:%1px;}").arg(tileHeight));
    b->setAccessibleName(w.pattern.name);b->setToolTip(w.pattern.name);
    auto v=new QVBoxLayout(b);v->setContentsMargins(9,9,9,12);v->setSpacing(3);
    auto art=artWell(w,side,false,false);
    v->addWidget(art,1);
    v->addSpacing(3);
    QFont title=b->font();title.setPixelSize(15);title.setWeight(QFont::DemiBold);
    auto name=label(QFontMetrics(title).elidedText(w.pattern.name,Qt::ElideMiddle,side-26),"head");
    v->addWidget(name,0,Qt::AlignCenter);
    auto info=w.stage==Stage::Finished?QString("已完成  ·  %1 颗").arg(w.count()):QString("制作中  ·  %1 / %2").arg(w.count()).arg(w.goal());
    auto caption=label(info,"minor");
    QFont small=caption->font();small.setPixelSize(13);
    if(QFontMetrics(small).horizontalAdvance(info)>side-24){
        caption->setText(w.stage==Stage::Finished?QString("已完成 · %1").arg(w.count()):QString("制作中 · %1%").arg(w.goal()?100*w.count()/w.goal():0));
    }
    v->addWidget(caption,0,Qt::AlignCenter);b->setAccessibleDescription(info);
    for(auto l:b->findChildren<QLabel*>())l->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto erase=new AlbumDeleteButton(b,art);
    QObject::connect(erase,&QPushButton::clicked,b,std::move(remove));
    return b;
}
bool confirm(QString title,QString message,QString action,bool danger){
    Panel panel(title,428);auto note=label(message);note->setWordWrap(true);panel.body->addWidget(note);
    auto r=row(panel.body);r->addStretch();
    auto cancel=button("取消",{},[&]{panel.reject();});r->addWidget(cancel);
    r->addWidget(button(action,danger?"danger":"primary",[&]{panel.accept();}));
    cancel->setDefault(true);cancel->setFocus();return panel.run()==QDialog::Accepted;
}
void warn(QString message){
    Panel panel("温馨提示",440);auto l=label(message);l->setWordWrap(true);panel.body->addWidget(l);
    panel.body->addWidget(button("知道了","primary",[&]{panel.accept();}));panel.run();
}
}
