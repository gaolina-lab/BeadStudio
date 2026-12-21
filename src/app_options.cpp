#include "app.h"
#include "board_tools.h"
#include "shell.h"
using namespace ui;
namespace {
QVBoxLayout* compartment(QVBoxLayout* parent){
    auto well=new QFrame;
    well->setObjectName("well");parent->addWidget(well);
    auto inner=new QVBoxLayout(well);
    if(parent->spacing()<10){inner->setContentsMargins(10,7,10,7);inner->setSpacing(7);}
    else {inner->setContentsMargins(14,11,14,12);inner->setSpacing(9);}
    return inner;
}
QPixmap toolPreview(Tool tool){
    QPixmap preview(308,108);preview.setDevicePixelRatio(2);preview.fill(Qt::transparent);
    QPainter q(&preview);q.setRenderHint(QPainter::Antialiasing);
    q.translate(10,38);q.rotate(-11);
    const QColor coral("#ef6c70");
    if(tool.cap==1)BeadArt::tweezer(q,1,coral);
    else {
        tool.held=tool.cap;
        q.scale(.87,.87);
        BeadArt::tube(q,tool,coral,0);
    }
    return preview;
}

// Keep the keyboard handling and accessibility of a standard checkbox.
class Switch final : public QCheckBox {
public:
    explicit Switch(const QString& name):QCheckBox(name){setCursor(Qt::PointingHandCursor);}
    QSize sizeHint() const override {return {fontMetrics().horizontalAdvance(text())+57,33};}
    QSize minimumSizeHint() const override {return sizeHint();}
protected:
    bool hitButton(const QPoint& point) const override {return rect().contains(point);}
    void paintEvent(QPaintEvent*)override{
        QPainter q(this);q.setRenderHint(QPainter::Antialiasing);
        const double y=height()*.5;
        q.setPen(hasFocus()?QPen(QColor("#689588"),1.5):QPen(Qt::NoPen));
        q.setBrush(isChecked()?QColor("#4a857a"):QColor("#cbbda5"));
        q.drawRoundedRect(QRectF(2,y-10,37,20),10,10);
        const double knob=isChecked()?29:12;
        q.setPen(Qt::NoPen);q.setBrush(QColor(52,32,12,48));q.drawEllipse(QPointF(knob+.2,y+1),8.2,8.2);
        q.setBrush(BeadArt::gradient({knob,y-8},{knob,y+8},{{0,Qt::white},{1,QColor("#ffeac5")}}));q.drawEllipse(QPointF(knob,y),7.5,7.5);
        q.setPen(underMouse()?QColor("#397568"):QColor("#493b2d"));
        q.drawText(rect().adjusted(47,0,0,0),Qt::AlignLeft|Qt::AlignVCenter,text());
    }
};
}
void Studio::tools(){
    Panel p("工具盒",554);auto b=p.body;
    const bool narrow=p.width()<480;
    auto summary=row(compartment(b),12);
    auto image=label({});summary->addWidget(image);
    if(narrow){image->setFixedSize(94,33);image->setScaledContents(true);}
    auto caption=new QVBoxLayout;caption->setSpacing(4);summary->addLayout(caption,1);
    auto toolName=label({},"head");caption->addWidget(toolName);
    auto hint=label({},"minor");caption->addWidget(hint);hint->setWordWrap(true);
    auto selected=cur.work.tool;
    qint64 next=std::numeric_limits<qint64>::max();
    struct Option{QPushButton* button;int value;bool body,unlocked;};
    QList<Option> buttons;
    auto update=[&]{
        image->setPixmap(toolPreview(selected));
        toolName->setText(selected.cap==1?"镊子  ·  单颗夹取":
            QString("拼豆笔  ·  容量 %1 颗  ·  %2 连头").arg(selected.cap).arg(selected.tip));
        for(auto item:buttons){
            item.button->setChecked(item.value==(item.body?selected.cap:selected.tip));
            if(!item.body)item.button->setEnabled(item.unlocked&&selected.cap>1);
        }
    };
    auto group=[&](bool isCap,auto values,auto needs){
        auto grid=new QGridLayout;grid->setSpacing(narrow?5:8);b->addLayout(grid);
        for(int i=0;i<int(values.size());i++){
            int v=values[i],req=needs[i];bool unlocked=req<=total;
            if(!unlocked)next=std::min<qint64>(next,req);
            auto s=isCap&&v==1?QString("镊子"):QString("%1 颗").arg(v);
            auto btn=button(s+(unlocked?"":QString("\n%1 格").arg(req)),"toolChoice",[&,v,isCap]{
                if(isCap){
                    if(v!=selected.cap)selected.held=0;
                    selected.cap=v;
                }else selected.tip=v;
                update();
            });
            int cols=isCap?5:(narrow?3:6);grid->addWidget(btn,i/cols,i%cols);grid->setColumnStretch(i%cols,1);
            btn->setEnabled(unlocked);btn->setCheckable(true);
            btn->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            btn->setToolTip(unlocked?(isCap?"更换工具会先归还手中余豆":"只更换笔头，保留余豆"):QString("累计放满 %1 格可用").arg(req));
            buttons.append(Option{btn,v,isCap,unlocked});
        }
    };
    auto title=row(b);title->addWidget(label("工具与笔仓容量","head"));title->addStretch();
    title->addWidget(label("累计格数达到标注值后解锁","minor"));group(true,Caps,CapNeed);
    auto sub=label("笔头一次放几颗","head");b->addWidget(sub);
    group(false,Tips,TipNeed);
    hint->setText(QString("累计拼过 %1 格").arg(total)+(next<INT_MAX?QString("    ·    再拼 %1 格可用新工具").arg(next-total):"    ·    工具已全部解锁"));
    auto explain=label("点一次豆盒，镊子夹一颗，拼豆笔直接装满。右键归还。\n按 N 找下一个同色空位，R 调整落豆方向。空手可夹回已放的豆。\n滚轮缩放图案，中键拖动。按住空格看全图，双击中键复位。\n拖底板四角调整大小，双击角标恢复自动适配。","note");
    explain->setWordWrap(true);b->addWidget(explain);
    auto sync=[&]{sub->setText(selected.cap==1?"笔头  ·  换用拼豆笔后可选":"笔头一次放几颗");};
    for(auto opt:buttons)connect(opt.button,&QPushButton::clicked,&p,sync);
    update();sync();
    if(active()&&cur.work.stage==Stage::Editing){
        auto r=row(b,6);
        r->addWidget(button("撤销一笔",{},[&]{p.done(3);}));
        r->addWidget(button("看整板",{},[&]{p.done(4);}));
        r->addWidget(button(cur.work.full()?"查找差异":"找空格",{},[&]{p.done(5);}));
        r->addStretch();
        r->addWidget(button("使用","primary",[&]{p.accept();}));
        int a=p.run();
        if(a==1){cur.work.tool=selected;board.refresh();dock.refresh();dirty=true;flush();}
        if(a==3)board.undo();if(a==4)board.fit();if(a==5)board.inspect();
        board.activateWindow();
    }else{
        for(auto item:buttons)item.button->setEnabled(false);
        b->addWidget(label("打开制作中的底板后可以换工具。","minor"));p.run();
    }
}
void Studio::backup(){
    if(!guard())return;
    auto path=QFileDialog::getSaveFileName(nullptr,"导出整个作品库",QDir::homePath()+"/拼豆作品-"+QDate::currentDate().toString("yyyyMMdd")+".beadbackup","拼豆备份 (*.beadbackup)");
    if(path.isEmpty())return;
    if(!path.endsWith(".beadbackup",Qt::CaseInsensitive)){warn("请保留 .beadbackup 文件后缀。");return;}
    if(!store.backup(path))warn(store.error);else tip("已导出作品库");
}
void Studio::restore(){
    if(!guard())return;
    auto path=QFileDialog::getOpenFileName(nullptr,"选择备份",store.dir+"/snapshots","拼豆备份 (*.beadbackup)");
    if(path.isEmpty())return;
    if(!store.restore(path,true)){warn(store.error);return;}
    if(!confirm("恢复整个作品库？",QString("将用备份的 %1 件作品、%2 格累计进度替换本机的 %3 件作品、%4 格进度。恢复前会自动保留本机快照。").arg(store.backupCount).arg(store.backupTotal).arg(store.list().size()).arg(total),"替换并恢复",true))return;
    if(!store.restore(path)){warn(store.error);return;}
    total=store.total();loadDisplays();resumeLast();tip("已恢复作品库");
}
void Studio::settings(){
    Panel p("偏好设置",488);auto b=p.body;
    auto feedback=compartment(b);
    auto r=row(feedback);r->addWidget(label("手作音量","head"));auto s=new QSlider(Qt::Horizontal);s->setRange(0,100);
    s->setAccessibleName("手作音量");s->setMinimumHeight(26);
    s->setValue(qRound(volume*100));r->addWidget(s,1);auto n=label(QString::number(s->value())+"%","badge");n->setMinimumWidth(64);n->setAlignment(Qt::AlignCenter);r->addWidget(n);
    connect(s,&QSlider::valueChanged,&p,[&,this](int x){volume=x/100.f;prefs.setValue("volume",x);n->setText(QString::number(x)+"%");if(!x)playSound(Sound::Load,0);});
    connect(s,&QSlider::sliderReleased,&p,[this]{playSound(Sound::Place,volume);});
    auto check=[&](QString name,bool on,std::function<void(bool)> act){
        auto c=new Switch(name);c->setChecked(on);connect(c,&QCheckBox::toggled,&p,act);return c;
    };
    r=row(feedback);
    r->addWidget(check("减少动效",board.reduced,[this](bool v){board.reduced=v;prefs.setValue("reduce",v);qApp->setProperty("beadReducedMotion",v);}));
    auto pin=check("制作区置顶",prefs.value("always",false).toBool(),[this](bool v){top(v);});
    pin->setObjectName("pinWorkspaceSetting");
    pin->setToolTip("与豆盒栏图钉同步，置顶后仍可拖动底板和豆盒");
    r->addWidget(pin);
    if(failed)b->addWidget(button("有改动尚未保存，点击重试","danger",[&]{p.done(6);}));
    auto desktop=compartment(b);desktop->addWidget(label("桌面与窗口","head"));
    r=row(desktop);
    r->addWidget(button("找回窗口",{},[&]{p.done(3);}));
    r->addWidget(button("修复桌面图标",{},[]{auto err=createDesktopIcon();warn(err.isEmpty()?"桌面入口已就绪。":err);}));
    auto backupPane=compartment(b);backupPane->addWidget(label("作品库备份","head"));
    auto info=label("作品和进度仅保存在本机。恢复备份会替换整个作品库。","minor");info->setWordWrap(true);backupPane->addWidget(info);
    r=row(backupPane);r->addWidget(button("导出备份",{},[&]{p.done(4);}));r->addWidget(button("恢复备份…",{},[&]{p.done(5);}));
    r=row(b);r->addWidget(button("保存并退出","link",[&]{p.done(7);}));r->addStretch();
    r->addWidget(button("只看展览",{},[&]{p.done(8);}));
    r->addWidget(button("完成","primary",[&]{p.accept();}));
    switch(p.run()){
    case 3: dock.resetPosition();mode(false);if(active())board.fit();loadDisplays();break;
    case 4: backup();break;
    case 5: restore();break;
    case 6: guard();break;
    case 7: quit();break;
    case 8: if(displays.isEmpty())warn("先从相册选一件成品摆到桌面吧。");else if(guard())mode(true);break;
    }
}
