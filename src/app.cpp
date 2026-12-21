#include "app.h"
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
using namespace ui;

Studio::Studio():prefs(),tray(QApplication::windowIcon()){
    pending.setSingleShot(true);pending.setInterval(280);
    connect(&pending,&QTimer::timeout,this,[this]{flush();});
    dock.create=[this]{if(guard())choose();};
    dock.album=[this]{if(guard())album();};
    dock.settings=[this]{settings();};
    dock.pinRequested=[this](bool on){top(on);};
    dock.tools=[this]{if(guard())tools();};
    dock.finish=[this]{if(guard())finish();};
    dock.loaded=[this]{board.refresh();playSound(Sound::Load,volume);saveSoon();};
    dock.areaChanged=[this]{if(active())board.setArea(dock.area());};
    dock.folded=[this](bool small){
        if(small){syncDockOwner();board.hide();flush();}
        else if(active()&&!showOnly){board.show();raiseWorkspace();}
    };
    board.changed=[this](int n,Sound s){changed(n,s);};
    board.viewChanged=[this]{dock.refresh();saveSoon();};
    board.lift=[this]{QTimer::singleShot(0,this,[this]{seal();});};
    board.hint=[this](QString s){tip(s);};
    menu.addAction("打开工作台",this,[this]{wake();});
    menu.addAction("只看展览",this,[this]{if(guard())mode(true);});
    menu.addSeparator();
    menu.addAction("我的作品",this,[this]{if(!qApp->activeModalWidget()&&guard())album();});
    menu.addAction("偏好设置",this,[this]{if(!qApp->activeModalWidget())settings();});
    menu.addSeparator();
    menu.addAction("保存并退出",this,[this]{quit();});
    menu.setStyleSheet(sheet());
    tray.setToolTip("赛博拼豆");tray.setContextMenu(&menu);
    connect(&tray,&QSystemTrayIcon::activated,this,[this](auto why){if(why==QSystemTrayIcon::Trigger)wake();});
    for(auto sc:qApp->screens())watchScreen(sc);
    connect(qApp,&QGuiApplication::screenAdded,this,[this](QScreen* sc){watchScreen(sc);loadDisplays();});
    connect(qApp,&QGuiApplication::screenRemoved,this,[this]{QTimer::singleShot(0,this,[this]{loadDisplays();});});
    connect(qApp,&QCoreApplication::aboutToQuit,this,[this]{flush();});
    connect(qApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState s){
        if(s==Qt::ApplicationInactive&&dirty&&!failed)flush();
    });
    for(QWidget *win:QList<QWidget*>{&board,&dock}){
        win->installEventFilter(this);
        enableImages(win);
        auto key=[this,win](QKeySequence s,std::function<void()> act){
            auto k=new QShortcut(s,win);k->setAutoRepeat(false);connect(k,&QShortcut::activated,this,act);};
        key(QKeySequence::Quit,[this]{quit();});
        key(QKeySequence(Qt::Key_F6),[this]{if(!showOnly)mode(false);});
        if(win==&dock){
            key(QKeySequence(Qt::Key_N),[this]{if(active()&&!failed&&!dock.collapsed())board.inspect(true);});
            key(QKeySequence::Undo,[this]{if(active()&&!failed&&!dock.collapsed())board.undo();});
            key(QKeySequence(Qt::Key_R),[this]{if(active()&&!failed&&!dock.collapsed())board.rotateTip();});
        }
    }
}
Studio::~Studio(){
    board.removeEventFilter(this);dock.removeEventFilter(this);
    tray.hide();qDeleteAll(displays);
}
// A tool window without an owner can be left under another application
// when the player returns via the taskbar. Keep its coordinates independent.
void Studio::syncDockOwner(){
    auto bar=dock.windowHandle();
    if(!bar)return;
    QWindow* owner=active()&&!showOnly&&!dock.collapsed()&&board.isVisible()
        ?board.windowHandle():nullptr;
    if(bar->transientParent()!=owner)bar->setTransientParent(owner);
#ifdef Q_OS_WIN
    // The dock can already have an HWND when the first pattern is opened.
    // Qt's Windows plugin may defer a new transient parent until the next show.
    if(qApp->platformName()=="windows"){
        auto tool=reinterpret_cast<HWND>(dock.effectiveWinId());
        auto plate=owner?reinterpret_cast<HWND>(board.effectiveWinId()):nullptr;
        if(tool&&(!owner||plate)&&GetWindow(tool,GW_OWNER)!=plate)
            SetWindowLongPtrW(tool,GWLP_HWNDPARENT,reinterpret_cast<LONG_PTR>(plate));
    }
#endif
}
void Studio::raiseWorkspace(){
    syncDockOwner();
    if(showOnly||!dock.isVisible()||qApp->activeModalWidget())return;
    const bool pair=active()&&!dock.collapsed()&&board.isVisible()&&!board.isMinimized();
    if(!pair&&active()&&!dock.collapsed())return;
#ifdef Q_OS_WIN
    // Do not steal keyboard focus or break mouse capture during a long press.
    auto lift=[](QWidget& w){
        if(auto h=w.effectiveWinId())SetWindowPos(reinterpret_cast<HWND>(h),HWND_TOP,0,0,0,0,
            SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER);
    };
    if(pair)lift(board);
    lift(dock);
#else
    if(pair)board.raise();
    dock.raise();
#endif
}
bool Studio::eventFilter(QObject *obj,QEvent *ev){
    if(obj==&board||obj==&dock){
        if(ev->type()==QEvent::Show||ev->type()==QEvent::Hide)
            syncDockOwner();
        if(ev->type()==QEvent::WindowActivate||ev->type()==QEvent::WindowStateChange){
            // Let the OS finish restoring the active window before ordering the pair.
            QTimer::singleShot(0,this,[this]{
                auto focused=QApplication::activeWindow();
                if(qApp->applicationState()==Qt::ApplicationActive&&(focused==&board||focused==&dock))
                    raiseWorkspace();
            });
        }
    }
    return QObject::eventFilter(obj,ev);
}
void Studio::watchScreen(QScreen* s){
    connect(s,&QScreen::availableGeometryChanged,this,[this]{loadDisplays();});
}
void Studio::tip(QString s){QToolTip::showText(QCursor::pos(),s,nullptr,{},2600);}
void Studio::top(bool on){
    for(auto win:QList<QWidget*>{&board,&dock}){
        bool v=win->isVisible();
        win->setWindowFlag(Qt::WindowStaysOnTopHint,on);if(v)win->show();
    }
    prefs.setValue("always",on);
    dock.setPinned(on);
    syncDockOwner();
}
bool Studio::open(const QString& root){
    if(!store.open(root)){warn(store.error+"\n"+root);return false;}
    total=store.total();volume=prefs.value("volume",42).toInt()/100.f;
    board.reduced=prefs.value("reduce",false).toBool();top(prefs.value("always",false).toBool());
    qApp->setProperty("beadReducedMotion",board.reduced);
    if(QSystemTrayIcon::isSystemTrayAvailable())tray.show();
    if(!store.list().isEmpty()&&!store.snapshot(true))warn("本次自动备份失败。\n"+store.error);
    loadDisplays();resumeLast();
    QTimer::singleShot(0,this,[this]{
#ifdef Q_OS_MACOS
        extern QString createDesktopIcon();
        if(!prefs.value("askedAlias",false).toBool()){
            if(confirm("桌面入口","可以在桌面放一朵小花，下次双击即可回到工作台。也可以稍后在偏好设置里创建。","创建桌面替身")){
                auto s=createDesktopIcon();if(!s.isEmpty())warn(s);
            }
            prefs.setValue("askedAlias",true);
        }
#endif
        if(!active()&&store.list().isEmpty())choose();
    });
    return true;
}
void Studio::resumeLast(){
    auto id=prefs.value("last").toString();auto e=id.isEmpty()?Entry():store.get(id);
    if(e.work.id.isEmpty()||e.work.stage==Stage::Finished){
        e={};
        for(const auto &r:store.list())if(r.stage!=Stage::Finished){e=store.get(r.id);break;}
    }
    bind(std::move(e));
}
void Studio::bind(Entry e){
    board.bind(nullptr,{});dock.bind(nullptr);pending.stop();dirty=false;
    cur=std::move(e);prefs.setValue("last",cur.work.id);
    auto w=active()?&cur.work:nullptr;
    dock.bind(w);board.bind(w,dock.area());mode(false);
}
void Studio::mode(bool display){
    if(display&&!flush())return;
    showOnly=display;
    if(display)syncDockOwner();
    if(!display)dock.collapse(false);
    board.setVisible(!display&&active());dock.setVisible(!display);
    if(!display){
        if(active()){board.showNormal();board.raise();board.activateWindow();}
        raiseWorkspace();
    }
}
void Studio::wake(){
    if(auto w=qApp->activeModalWidget()){w->raise();w->activateWindow();return;}
    mode(false);if(!active()){if(store.list().isEmpty())choose();else album();}
}
void Studio::quit(){
    if(auto w=qApp->activeModalWidget()){w->raise();w->activateWindow();return;}
    if(!closing&&guard()){closing=true;prefs.sync();tray.hide();qApp->exit(0);}
}
void Studio::saveSoon(){if(active()&&!failed){dirty=true;if(!pending.isActive())pending.start();}}
bool Studio::commit(Entry &e){
    if(!store.write(e,total)){warn("保存失败。请检查磁盘空间及写入权限。\n"+store.error);return false;}
    ++e.revision;return true;
}
bool Studio::flush(){
    pending.stop();if(!active()||!dirty)return true;
    if(store.write(cur,total)){
        ++cur.revision;dirty=false;
        if(failed)dock.bind(&cur.work);
        failed=false;board.setEnabled(true);return true;
    }
    if(!failed){
        failed=true;board.setEnabled(false);dock.bind(nullptr);
        QTimer::singleShot(0,this,[this]{if(failed)guard();});
    }
    return false;
}
bool Studio::guard(){
    if(!failed)return flush();
    if(confirm("有改动尚未保存","已暂停编辑。请检查本机存储空间和权限。取消后可在偏好设置里重试。\n"+store.error,"重试保存")){
        if(flush()){dock.refresh();return true;}
        warn("仍未保存。请保留本窗口，解决磁盘问题后再试。");
    }
    return false;
}
void Studio::changed(int credit,Sound s){
    auto prev=total;total+=credit;dirty=true;
    const bool ok=flush();
    auto passed=[&](int threshold){return prev<threshold&&total>=threshold;};
    if(ok&&(std::any_of(CapNeed.begin(),CapNeed.end(),passed)||std::any_of(TipNeed.begin(),TipNeed.end(),passed)))dock.glow();
    if(ok)playSound(s,volume);
    dock.refresh();
}
bool Studio::create(const Pattern& p,const Work *practice){
    if(!flush())return false;
    Entry e;e.work=newWork(p);
    if(practice){
        e.work.placed=practice->placed;
        e.work.credited=practice->credited;
    }
    if(!commit(e))return false;
    bind(std::move(e));
    if(!prefs.value("firstHint",false).toBool()){
        prefs.setValue("firstHint",true);
        QTimer::singleShot(400,this,[this]{
            if(active()&&dock.isVisible()&&!qApp->activeModalWidget()&&volume>0)
                QToolTip::showText(dock.geometry().center(),"点彩色豆盒取一颗，再点底板上的浅色圆点。",nullptr,{},4200);
        });
    }
    return true;
}
void Studio::finish(){
    if(!active())return;
    auto& w=cur.work;
    if(w.stage==Stage::Editing){
        if(!w.full()){board.inspect();return;}
        int diff=0;for(int i=0;i<w.placed.size();i++)diff+=w.placed[i]!=w.pattern.target[i];
        Panel p("最后看一眼",438);
        const auto summary=diff?QString("有 %1 颗和图纸颜色不同，可以保留你的配色。").arg(diff)
                               :QStringLiteral("每一颗都就位了。");
        auto note=label(summary+"\n下一步，按住底板左上角的橙色拉片，向右拖动铺纸。");
        note->setWordWrap(true);p.body->addWidget(note);
        auto r=row(p.body);r->addWidget(button("返回制作","link",[&]{p.reject();}));r->addStretch();
        if(diff)r->addWidget(button("查看差异",{},[&]{p.done(3);}));
        r->addWidget(button(diff?"保留当前配色":"开始铺纸","primary",[&]{p.accept();}));
        int result=p.run();if(result==3){board.inspect();return;}if(result!=1)return;
        w.stage=Stage::Covering;w.heat.fill(0);w.paper=w.peel=0;board.refresh();changed(0,Sound::Paper);return;
    }
    int i=int(w.stage)-1;if(i<0||i>3)return;
    const QStringList names={"铺平熨纸","熨平豆子","揭开熨纸","取下作品"};
    const QStringList tips={"按住橙色拉片向右拖动。中途松手，可以从拉片处继续。",
        "按住鼠标来回移动熨斗，把圆豆熨成连片。最后照着亮圈补熨。",
        "按住橙色拉片向右拖动，揭开熨纸。",
        "按住底板下方的对比按钮查看原来的豆子。点击「取下作品」保存到相册。"};
    Panel p(names.at(i),446);auto note=label(tips.at(i));note->setWordWrap(true);p.body->addWidget(note);
    auto r=row(p.body);r->addWidget(button("返回制作","link",[&]{p.done(3);}));r->addStretch();
    r->addWidget(button("自己动手",{},[&]{p.reject();}));r->addWidget(button("直接"+names.at(i),"primary",[&]{p.accept();}));
    int result=p.run();
    if(result==1)board.advanceFinish();
    if(result==3){
        w.stage=Stage::Editing;w.paper=w.peel=0;w.heat.fill(0);
        board.refresh();changed(0,Sound::Paper);
    }
}
void Studio::seal(){
    if(!active()||cur.work.stage!=Stage::Lifting||!guard())return;
    auto copy=cur;copy.work.stage=Stage::Finished;copy.work.tool.held=0;
    if(!commit(copy))return;
    celebrationId=copy.work.id;
    playSound(Sound::Lift,volume);
    bind({});album(copy.work.id);
    celebrationId.clear();
}
