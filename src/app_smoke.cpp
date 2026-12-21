#include "app.h"
#include "strawberry.h"
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif
// Runs with a disposable database and preference directory, never a player's work.
int Studio::smoke(const QString& dir){
    if(!store.open(dir))return 1;
    auto out=qEnvironmentVariable("BEAD_CAPTURE_DIR");
    if(!out.isEmpty())QDir().mkpath(out);
    volume=0;bool ok=true;prefs.setValue("firstHint",true);
    auto shot=[&](QWidget *w,QString name){
        qInfo()<<"GUI check"<<name;
        if(w&&!out.isEmpty())ok=w->grab().save(out+"/"+name+".png")&&ok;
    };
    auto dialog=[&](QString name,QString click="",int delay=40,QString expected={}){
        QTimer::singleShot(delay,this,[&,name,click,expected]{
            auto m=qApp->activeModalWidget();
            if(!m)for(auto top:QApplication::topLevelWidgets())if(top->isVisible()&&dynamic_cast<QDialog*>(top)){m=top;break;}
            if(!m){ok=false;return;}
            if(!expected.isEmpty()&&!m->findChild<QWidget*>(expected))ok=false;
            if(name=="33-pen"){
                for(auto b:m->findChildren<QPushButton*>("toolChoice")){
                    if(b->isEnabled()&&b->text()=="6 颗"){b->click();break;}
                }
            }
            shot(m,name);
            if(name=="01-choose"){
                auto pages=m->findChild<QStackedWidget*>("starterGallery");
                const auto tiles=m->findChildren<QPushButton*>("designTile");
                if(!pages||tiles.size()!=20){ok=false;m->close();return;}
                for(auto t:tiles)if(t->isVisible()&&(t->height()<130||t->width()<90))ok=false;
                for(auto tab:m->findChildren<QPushButton*>("category"))
                    if(tab->text()=="名画精选")tab->click();
                if(auto mode=m->findChild<QPushButton*>("galleryView");mode&&mode->isVisible()){
                    shot(m,"01-grids");mode->click();shot(m,"01-beads");mode->click();
                }
                for(auto tab:m->findChildren<QPushButton*>("category"))
                    if(tab->text()=="像素小品")tab->click();
                if(pages->currentIndex()==0)ok=false;
                shot(m,"01-pixels");
            }
            if(name=="23-gallery"){
                for(auto tab:m->findChildren<QPushButton*>("category"))
                    if(tab->text()=="名画精选")tab->click();
                shot(m,name);
            }
            if(!click.isEmpty()){
                for(auto b:m->findChildren<QPushButton*>()){
                    if((b->text()==click||b->accessibleName()==click)&&b->isVisible()){
                        if(b->objectName()=="tile"&&b->height()<144)ok=false;
                        b->click();return;
                    }
                }
                ok=false;
            }
            m->close();
        });
    };
    auto timeout=new QTimer(this);timeout->setSingleShot(true);
    connect(timeout,&QTimer::timeout,this,[]{
        auto *m=qApp->activeModalWidget();
        if(m)qWarning()<<"GUI check timed out"<<m->metaObject()->className()<<m->objectName()<<m->windowTitle();
        std::exit(89);
    });timeout->start(24000);
    dock.show();
    dialog("01-choose","暮海灯塔");choose();
    if(!ok||!active()||cur.work.goal()==0||!board.isVisible())return 2;
    auto paired=[&]{
        if(!dock.windowHandle()||!board.windowHandle()||
           dock.windowHandle()->transientParent()!=board.windowHandle())return false;
#ifdef Q_OS_WIN
        if(qApp->platformName()=="windows"){
            auto bar=reinterpret_cast<HWND>(dock.winId());
            auto plate=reinterpret_cast<HWND>(board.winId());
            if(GetWindow(bar,GW_OWNER)!=plate)return false;
        }
#endif
        return true;
    };
    if(!paired())return 22;
    shot(&board,"02-board");shot(&dock,"03-dock");
    dialog("04-tools");tools();
    dialog("05-prefs");settings();
    if(!ok)return 3;
    auto id=cur.work.id;
    auto& w=cur.work;
    auto sendClick=[](QWidget* widget,QPointF pos){
        for(auto kind:{QEvent::MouseButtonPress,QEvent::MouseButtonRelease}){
            QMouseEvent event(kind,pos,widget->mapToGlobal(pos),Qt::LeftButton,
                              kind==QEvent::MouseButtonPress?Qt::LeftButton:Qt::NoButton,Qt::NoModifier);
            QCoreApplication::sendEvent(widget,&event);
        }
    };
    for(auto b:dock.findChildren<QAbstractButton*>("beadBin"))if(b->isVisible()){
        sendClick(b,b->rect().center());break;
    }
    if(w.tool.held!=1)return 18;
    int idx=0;while(idx<w.placed.size()&&!w.pattern.target.at(idx))++idx;
    if(w.cell<8)board.inspect();
    const auto cellPos=QPointF(board.width()*.5,board.height()*.5)+
        (QPointF(idx%w.pattern.w+.5,idx/w.pattern.w+.5)-w.center)*w.cell;
    sendClick(&board,cellPos);
    if(w.count()!=1||total!=1||store.get(id).work.count()!=1)return 19;
    // A deterministic picture, no file chooser or access to the user's photos.
    QImage source(240,240,QImage::Format_RGBA8888);source.fill(Qt::transparent);
    {
        QPainter painter(&source);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.translate(120,120);
        for(int i=0;i<6;++i){
            painter.setBrush(QColor(i%2?"#ffa18b":"#ff705a"));
            painter.drawEllipse(QPointF(0,-66),36,42);painter.rotate(60);
        }
        painter.setBrush(QColor("#ffb728"));painter.drawEllipse(QPointF(),36,36);
    }
    const QString path=dir+"/花朵.png";
    if(!source.save(path))return 28;
    auto drop=[&](QWidget *target){
        QMimeData data;data.setUrls({QUrl::fromLocalFile(path)});
        const auto pt=target->rect().center();
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
        QDragEnterEvent enter(QPointF(pt),Qt::CopyAction|Qt::MoveAction,&data,Qt::LeftButton,Qt::NoModifier);
#else
        QDragEnterEvent enter(pt,Qt::CopyAction|Qt::MoveAction,&data,Qt::LeftButton,Qt::NoModifier);
#endif
        QCoreApplication::sendEvent(target,&enter);
        if(!enter.isAccepted()||enter.dropAction()!=Qt::CopyAction)return false;
        auto glow=target->findChild<QWidget*>("imageDropHint");
        if(!glow||glow->isHidden())return false;
        shot(target,"12-drop");
        QDropEvent event(pt,Qt::CopyAction|Qt::MoveAction,&data,Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(target,&event);
        return event.isAccepted()&&event.dropAction()==Qt::CopyAction&&glow->isHidden();
    };
    auto handlePreview=[&](bool submit,QString capture){
        bool ready=false;
        QEventLoop wait;
        QTimer poll;poll.setInterval(24);
        QElapsedTimer elapsed;elapsed.start();
        connect(&poll,&QTimer::timeout,&wait,[&]{
            auto *m=qApp->activeModalWidget();
            if(elapsed.elapsed()>4800){
                if(m)m->close();
                wait.quit();return;
            }
            if(!m||m->objectName()!="importPreview")return;
            auto *button=m->findChild<QPushButton*>("importSubmit");
            auto *cancel=m->findChild<QPushButton*>("importCancel");
            if(!button||!button->isEnabled()||!cancel||elapsed.elapsed()<340)return;
            poll.stop();ready=true;
            shot(m,capture);
            (submit?button:cancel)->click();wait.quit();
        });
        poll.start();wait.exec();
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        return ready;
    };
#ifdef Q_OS_MACOS
    // Cocoa applies the initial native window frame asynchronously.
    QEventLoop settled;
    QTimer::singleShot(200,&settled,&QEventLoop::quit);
    settled.exec();
#endif
    const auto beforeFrame=board.geometry();
    const auto beforeCenter=w.center;
    if(!drop(&board)||!handlePreview(false,"13-preview"))return 29;
    if(w.id!=id||beforeCenter!=w.center||board.geometry()!=beforeFrame||
       store.list().size()!=1||w.count()!=1||total!=1||importing){
        qWarning()<<"Cancel preview changed state"<<(w.id==id)<<beforeCenter<<w.center
                  <<beforeFrame<<board.geometry()<<store.list().size()<<w.count()<<total<<importing;
        return 30;
    }
    board.undo();
    if(w.count()!=0||total!=1)return 20;
    sendClick(&board,cellPos);
    if(w.count()!=1||total!=1)return 21;
    // Leave the last gap for the real input path. Filling and reopening it
    // must never enter the one-shot celebration state.
    const int last=w.pattern.target.lastIndexOf(char(w.pattern.target.at(idx)));
    if(last==idx)return 31;
    for(int i=0;i<w.placed.size();++i)if(i!=last&&w.pattern.target[i]){
        w.placed[i]=w.pattern.target[i];w.credited.setBit(i);
    }
    w.tool.held=1;w.tool.color=static_cast<unsigned char>(w.pattern.target.at(last));
    changed(w.goal()-2,Sound::Place);resumeLast();
    board.inspect();
    const auto endPos=QPointF(board.width()*.5,board.height()*.5)+
        (QPointF(last%w.pattern.w+.5,last/w.pattern.w+.5)-w.center)*w.cell;
    sendClick(&board,endPos);
    if(!w.full()||!celebrationId.isEmpty())return 32;
    board.undo();
    if(w.full()||!celebrationId.isEmpty())return 33;
    sendClick(&board,endPos);
    if(!celebrationId.isEmpty())return 34;
    if(w.id!=id||!w.full()||total!=w.goal())return 4;
    shot(&board,"06-complete");
    dialog("07-confirm","开始铺纸");finish();
    if(w.stage!=Stage::Covering)return 5;
    board.advanceFinish();resumeLast();if(w.stage!=Stage::Heating)return 6;
    board.advanceFinish();board.advanceFinish();
    if(w.stage!=Stage::Lifting)return 7;
    // Force a stale revision. Failed commits must not celebrate or lose the work.
    const auto revision=cur.revision;
    cur.revision=revision+1;
    dialog("14-retry");seal();
    if(w.stage!=Stage::Lifting||!celebrationId.isEmpty()||
       store.get(id).work.stage!=Stage::Lifting)return 35;
    cur.revision=revision;
    dialog("08-detail","返回相册",445,"celebration");dialog("09-album","",850);seal();
    if(!ok||active()||store.list().size()!=1)return 8;
    dialog("15-reopen","返回相册",80,"artwork");detail(id);
    if(!ok||!celebrationId.isEmpty())return 36;
    auto e=store.get(id);
    if(e.work.stage!=Stage::Finished)return 9;
    dialog("10-place","放好",65);arrange(e);
    if(!e.art.visible||!displays.contains(id)||!displays[id]->windowFlags().testFlag(Qt::WindowTransparentForInput))return 10;
    if(!create(e.work.pattern)||cur.work.id==id||cur.work.count()!=0||!displays.contains(id))return 11;
    dock.collapse(true);if(board.isVisible()||!dock.isVisible()||dock.windowHandle()->transientParent())return 12;
    dock.collapse(false);if(!paired())return 23;
    const auto keep=dock.geometry();
    const auto current=cur.work.id;
    dock.hide();
    wake();
    if(!paired()||!dock.isVisible()||cur.work.id!=current||dock.geometry()!=keep)return 27;
    // Pinning affects the window stacking order only. Verify a real full
    // pen survives the switch, preference sync, dragging and folding.
    auto pin=dock.findChild<QAbstractButton*>("pinWorkspace");
    if(!pin||!pin->isVisible()||pin->isChecked())return 68;
    dialog("33-pen","使用");tools();
    if(!ok||w.tool.cap!=6||w.tool.held)return 74;
    for(auto bin:dock.findChildren<QAbstractButton*>("beadBin"))if(bin->isVisible()){
        sendClick(bin,bin->rect().center());break;
    }
    const auto ink=w.tool.color;
    if(!ink||w.tool.held!=6||!flush()||store.get(current).work.tool.held!=6)return 69;
    if(w.cell<8)board.inspect();
    const auto at=QPointF(board.width()*.4,board.height()*.43);
    QMouseEvent hover(QEvent::MouseMove,at,board.mapToGlobal(at),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QCoreApplication::sendEvent(&board,&hover);
    shot(&board,"34-pen-full");
    const auto originalBoard=board.geometry();
    const auto beforePin=w.center;
    const auto beforeCell=w.cell;
    auto pinned=[&](bool expected){
        return paired()&&pin->isChecked()==expected&&prefs.value("always").toBool()==expected&&
               board.windowFlags().testFlag(Qt::WindowStaysOnTopHint)==expected&&
               dock.windowFlags().testFlag(Qt::WindowStaysOnTopHint)==expected&&
               w.id==current&&w.tool.held==6&&w.tool.color==ink&&w.count()==0&&
               w.center==beforePin&&qFuzzyCompare(w.cell,beforeCell);
    };
    sendClick(pin,pin->rect().center());
    if(!pinned(true)||board.geometry()!=originalBoard||dock.geometry()!=keep)return 24;
    shot(&dock,"31-pinned");
    const auto grip=QPointF(13,board.height()*.5);
    const auto offset=QPointF(9,6);
    auto dragEdge=[&](QEvent::Type kind,QPointF loc){
        QMouseEvent event(kind,loc,board.mapToGlobal(loc),
                          kind==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                          kind==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
        QCoreApplication::sendEvent(&board,&event);
    };
    dragEdge(QEvent::MouseButtonPress,grip);
    dragEdge(QEvent::MouseMove,grip+offset);
    dragEdge(QEvent::MouseButtonRelease,grip);
    if(!pinned(true)||board.geometry()!=originalBoard.translated(offset.toPoint()))return 70;
    dock.collapse(true);dock.collapse(false);
    if(!pinned(true)||!pin->isVisible())return 71;
    QTimer::singleShot(70,this,[&]{
        auto modal=qApp->activeModalWidget();
        auto setting=modal?modal->findChild<QCheckBox*>("pinWorkspaceSetting"):nullptr;
        if(!setting||!setting->isChecked())ok=false;
        else {shot(modal,"32-pinned-settings");setting->click();}
        if(modal)modal->close();
    });
    settings();
    if(!ok||!pinned(false))return 25;
    sendClick(pin,pin->rect().center());
    if(!pinned(true))return 72;
    sendClick(pin,pin->rect().center());
    if(!pinned(false)||board.geometry()!=originalBoard.translated(offset.toPoint())||dock.geometry()!=keep)return 73;
    mode(true);if(dock.isVisible())return 13;
    wake();if(!dock.isVisible()||!board.isVisible()||!paired())return 14;
    if(!store.backup(dir+"/roundtrip.beadbackup")||!store.restore(dir+"/roundtrip.beadbackup"))return 15;
    if(store.total()!=total||store.list().size()!=2)return 16;
    dialog("11-album");album();
    if(!drop(&board)||!handlePreview(true,"16-from-file"))return 37;
    if(!active()||w.id==current||w.goal()==0||store.list().size()!=3)return 38;
    const auto incoming=w.pattern;
    if(qApp->platformName()=="offscreen"){
        // Only the private in-process clipboard provided by Qt's test backend.
        QApplication::clipboard()->setImage(source);
        board.activateWindow();board.setFocus();qApp->processEvents();
        QKeyEvent paste(QEvent::KeyPress,Qt::Key_V,Qt::ControlModifier,"v");
        QCoreApplication::sendEvent(&board,&paste);
        if(!handlePreview(true,"17-from-clipboard")||store.list().size()!=4||
           w.pattern.target!=incoming.target||w.pattern.palette!=incoming.palette||
           w.pattern.w!=incoming.w||w.pattern.h!=incoming.h)return 39;
        // Exercise the actual chooser button and its file dialog as well.
        // This backend never shows a system dialog or touches a real clipboard.
        QTimer picker;
        int step=0;
        picker.setInterval(35);
        connect(&picker,&QTimer::timeout,this,[&]{
            auto m=qApp->activeModalWidget();
            if(!m)return;
            if(step==0){
                if(auto card=m->findChild<QAbstractButton*>("choosePhoto")){
                    ++step;
                    QTimer::singleShot(0,card,&QAbstractButton::click);
                }
            }else if(step==1){
                if(auto file=qobject_cast<QFileDialog*>(m)){
                    ++step;
                    // macOS resolves /var to /private/var. Let the file model
                    // settle and fill the focused name field in the Qt picker.
                    file->setDirectory(QFileInfo(path).canonicalPath());
                    QTimer::singleShot(150,file,[file,path]{
                        const auto name=QFileInfo(path).fileName();
                        file->selectFile(name);
                        if(auto input=file->findChild<QLineEdit*>("fileNameEdit"))
                            input->setText(name);
                        QMetaObject::invokeMethod(file,"accept",Qt::QueuedConnection);
                    });
                }
            }else if(step==2){
                auto submit=m->findChild<QPushButton*>("importSubmit");
                if(submit&&submit->isEnabled()){++step;picker.stop();submit->click();}
            }
        });
        picker.start();choose();
        if(step!=3||!active()||store.list().size()!=5||w.pattern.target!=incoming.target||
           w.pattern.palette!=incoming.palette||w.pattern.w!=incoming.w||w.pattern.h!=incoming.h)return 40;
    }
    // A small, entirely hand-placed sample through the same drop -> preview ->
    // dock -> board path. Do not use the pre-filled fixture for this case.
    QImage heart(64,64,QImage::Format_RGBA8888);heart.fill(Qt::transparent);
    const char *pixels[]={".xx.xx.","xxxxxxx","xxxxxxx",".xxxxx.","..xxx..","...x..."};
    for(int y=0;y<6;++y)for(int x=0;x<7;++x)
        if(pixels[y][x]=='x')heart.setPixelColor(28+x,29+y,QColor("#e13636"));
    if(!heart.save(path)||!drop(&board)||!handlePreview(true,"18-small"))return 41;
    if(!QFile::remove(path))return 42;
    const auto heartId=w.id;
    const auto oldTotal=total;
    resumeLast();
    if(w.id!=heartId||w.goal()!=27||w.count()!=0)return 43;
    if(w.cell<12){
        const auto at=QPointF(board.rect().center());
        QWheelEvent wheel(at,board.mapToGlobal(at),{},QPoint(0,120*8),Qt::NoButton,
                          Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(&board,&wheel);
    }
    for(int i=0;i<w.placed.size();++i)if(auto wanted=w.pattern.target.at(i)){
        for(auto b:dock.findChildren<QAbstractButton*>())if(b->isVisible()&&
                b->toolTip().startsWith(QString("%1  ·").arg(int(wanted),2,10,QChar('0')))){
            sendClick(b,b->rect().center());break;
        }
        if(w.tool.held!=1||w.tool.color!=wanted)return 44;
        const auto pos=QPointF(board.width()*.5,board.height()*.5)+
            (QPointF(i%w.pattern.w+.5,i/w.pattern.w+.5)-w.center)*w.cell;
        sendClick(&board,pos);
        if(w.placed.at(i)!=wanted||!celebrationId.isEmpty())return 45;
    }
    if(!w.full()||total!=oldTotal+w.goal())return 46;
    dialog("19-check","开始铺纸");finish();
    if(w.stage!=Stage::Covering)return 47;
    board.advanceFinish();resumeLast();if(w.stage!=Stage::Heating)return 48;
    board.advanceFinish();board.advanceFinish();
    if(w.stage!=Stage::Lifting||!celebrationId.isEmpty())return 49;
    board.reduced=true;
    dialog("20-take","直接取下作品");
    dialog("21-reduced","返回相册",245,"completedStatic");dialog("22-library","",480);
    finish();
    QEventLoop awaitLift;
    QTimer::singleShot(650,&awaitLift,&QEventLoop::quit);awaitLift.exec();
    if(active()||store.get(heartId).work.stage!=Stage::Finished||!celebrationId.isEmpty())return 50;
    const auto libraryCount=store.list().size();
    dialog("23-gallery","戴珍珠耳环的少女");choose();
    if(!ok||!active()||store.list().size()!=libraryCount+1)return 51;
    const auto design=museumPatterns().at(1);
    resumeLast();
    if(w.pattern.name!=design.name||w.pattern.target!=design.target||
       w.pattern.palette!=design.palette||w.count()!=0)return 52;
    shot(&board,"24-gallery-board");
    // DS-02: count actual windows, not just the layers in a screenshot.
    // Outside the board and dock only explicitly placed, click-through art
    // may remain visible. A window with a transparent paint is still a window.
    const auto desktopClear=[&]{
        for(auto *win:QApplication::topLevelWidgets()){
            if(!win->isVisible()||win==&board||win==&dock||win->windowType()==Qt::ToolTip)continue;
            if(displays.values().contains(win)&&win->windowFlags().testFlag(Qt::WindowTransparentForInput))continue;
            qWarning()<<"Unexpected desktop window"<<win->windowTitle()<<win->geometry();
            return false;
        }
        return true;
    };
    const auto beforePractice=total;
    dialog("25-starter","试拼草莓牛奶");choose();resumeLast();
    if(!active()||w.pattern.target!=milkStudio().pattern.target||
       w.placed!=milkStudio().placed||total!=beforePractice)return 60;
    if(!desktopClear()||!paired())return 53;
    const auto area=board.screen()->availableGeometry();
    const auto window=board.geometry(),bar=dock.geometry();
    if(window.intersects(bar)||window.width()>area.width()*.7||window.height()>area.height()*.7)return 62;
    auto captureDesktop=[&](const QString& file){
        if(out.isEmpty())return true;
        // The PNG is transparent in all uncovered areas. Never capture the
        // screen or neighbouring programs to make the test image.
        const auto dpr=board.devicePixelRatioF();
        QImage view(area.size()*dpr,QImage::Format_ARGB32_Premultiplied);
        view.setDevicePixelRatio(dpr);view.fill(Qt::transparent);
        QPainter q(&view);
        q.drawPixmap(board.pos()-area.topLeft(),board.grab());
        q.drawPixmap(dock.pos()-area.topLeft(),dock.grab());
        q.end();
        return view.save(out+"/"+file+".png");
    };
    if(!captureDesktop("25-desktop"))return 54;
    // Reproduce the selected-colour, zoomed view with a genuine load,
    // N, overview and fold cycle. No action should enlarge the workspace.
    auto focus=board.rect().center().toPointF();
    auto wheel=[&](int angle){
        QWheelEvent e(focus,board.mapToGlobal(focus),{},QPoint(0,angle),Qt::NoButton,
                      Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(&board,&e);
    };
    for(auto b:dock.findChildren<QAbstractButton*>()){
        if(b->isVisible()&&b->toolTip().startsWith("02  ·")){
            sendClick(b,b->rect().center());break;
        }
    }
    const auto fit=w.cell;
    const auto unchanged=w.placed;
    if(w.tool.color!=2||w.tool.held!=1)return 63;
    wheel(30);
    if(w.cell<=fit||w.cell>=fit*1.2)return 64;
    wheel(120*18);
    QKeyEvent findNext(QEvent::KeyPress,Qt::Key_N,Qt::NoModifier);
    QCoreApplication::sendEvent(&board,&findNext);
    if(window!=board.geometry()||bar!=dock.geometry()||!desktopClear()||
       !captureDesktop("28-zoom"))return 65;
    const auto closeup=w.center;
    const auto cell=w.cell;
    QKeyEvent space(QEvent::KeyPress,Qt::Key_Space,Qt::NoModifier);
    QCoreApplication::sendEvent(&board,&space);
    if(!captureDesktop("29-overview")||window!=board.geometry())return 66;
    wheel(-120*40);
    QKeyEvent release(QEvent::KeyRelease,Qt::Key_Space,Qt::NoModifier);
    QCoreApplication::sendEvent(&board,&release);
    if(!qFuzzyCompare(w.cell,cell)||w.center!=closeup||w.placed!=unchanged)return 67;
    const auto held=w.tool.held;
    const auto color=w.tool.color;
    const auto center=w.center;
    const auto scale=w.cell;
    dock.collapse(true);
    if(board.isVisible()||!dock.isVisible()||!desktopClear())return 55;
    shot(&dock,"30-folded");
    dock.collapse(false);
    if(!desktopClear()||!board.isVisible()||!paired()||window!=board.geometry()||bar!=dock.geometry()||
       held!=w.tool.held||color!=w.tool.color||center!=w.center||!qFuzzyCompare(scale,w.cell))return 56;
    mode(true);
    if(!desktopClear()||board.isVisible()||dock.isVisible())return 57;
    wake();
    if(!desktopClear()||!board.isVisible()||!paired())return 58;
    bind({});
    if(!desktopClear()||board.isVisible())return 59;
    // Verify the built-in demonstration actually opens a generated preview.
    // Cancelling must not add a second piece or alter the album.
    const auto savedCount=store.list().size();
    QTimer demo;int state=0;
    connect(&demo,&QTimer::timeout,this,[&]{
        auto m=qApp->activeModalWidget();if(!m)return;
        if(state==0){
            auto button=m->findChild<QPushButton*>("cookieDemo");
            if(!button){m->close();return;}
            ++state;QTimer::singleShot(0,button,&QPushButton::click);
        }else if(state==1&&m->objectName()=="importPreview"){
            auto submit=m->findChild<QPushButton*>("importSubmit");
            if(!submit||!submit->isEnabled())return;
            ++state;
            QTimer::singleShot(320,m,[&,m]{
                shot(m,"26-example");
                auto split=m->findChild<QCheckBox*>("splitPreview");
                if(!split||!split->isChecked()){ok=false;}
                else {split->click();shot(m,"27-example-beads");}
                ++state;m->close();
            });
        }else if(state==3&&m->objectName()=="sheet"){
            ++state;demo.stop();m->close();
        }
    });
    demo.start(30);choose();
    if(state!=4||store.list().size()!=savedCount)return 61;

    // Exercise a real card and its child button in this disposable library.
    // The two milk bottles have the same name but independent work IDs.
    auto sample=milkStudio();
    if(!create(sample.pattern,&sample))return 75;
    const auto editingId=w.id;
    const auto credited=total;
    const auto runCard=[&](QString filter,QString targetId,bool accept,bool failBackup=false){
        auto target=store.get(targetId);
        const auto n=store.list().size();
        int step=0;
        QTimer poll;
        connect(&poll,&QTimer::timeout,this,[&]{
            auto panel=qApp->activeModalWidget();
            if(!panel)return;
            const auto fail=[&]{
                qWarning()<<"album check failed at"<<step<<panel->windowTitle();
                step=-1;panel->close();
            };
            if(step<0){panel->close();return;}
            if(step==2){
                if(panel->windowTitle()!="删除这件作品？")return fail();
                auto confirmDelete=panel->findChild<QPushButton*>("danger");
                bool safe=false,named=false;
                for(auto b:panel->findChildren<QPushButton*>())if(b->text()=="取消")safe=b->isDefault();
                for(auto l:panel->findChildren<QLabel*>())named|=l->text().contains(target.work.pattern.name);
                if(!confirmDelete||!safe||!named)return fail();
                step=failBackup?3:4;
                if(accept)confirmDelete->click();
                else{
                    shot(panel,"36-delete-confirm");
                    QKeyEvent key(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
                    QCoreApplication::sendEvent(panel,&key);
                }
                return;
            }
            if(step==3){
                if(panel->windowTitle()!="温馨提示")return fail();
                step=4;panel->close();return;
            }
            if(panel->windowTitle()!="我的作品")return fail();
            QPushButton *tab=nullptr;
            for(auto b:panel->findChildren<QPushButton*>())if(b->text().startsWith(filter+"  "))tab=b;
            if(!tab)return fail();
            if(step==0){step=1;tab->click();return;}
            if(!tab->isChecked())return fail();
            if(step==4){step=5;poll.stop();panel->close();return;}
            auto tiles=panel->findChildren<QPushButton*>("tile");
            QPushButton *card=nullptr;
            for(auto t:tiles){
                QEvent leave(QEvent::Leave);QCoreApplication::sendEvent(t,&leave);
                if(!card&&t->accessibleName()==target.work.pattern.name)card=t;
            }
            if(!card)return fail();
            auto erase=card->findChild<QPushButton*>("deleteWork");
            auto art=card->findChild<QWidget*>("artwork");
            if(!erase||!art||erase->isVisible())return fail();
            const auto before=art->geometry();
            const QPointF pt=card->rect().center();
            QEnterEvent enter(pt,card->mapTo(panel,pt),card->mapToGlobal(pt));
            QCoreApplication::sendEvent(card,&enter);
            const auto box=erase->geometry();
            if(!erase->isVisible()||!before.contains(box)||before!=art->geometry()||
               box.left()>before.left()+10||box.bottom()<before.bottom()-10||
               card->childAt(box.center())!=erase||card->childAt(pt.toPoint()))return fail();
            if(!accept){
                QEvent leave(QEvent::Leave);QCoreApplication::sendEvent(card,&leave);
                if(erase->isVisible()||art->geometry()!=before)return fail();
                QCoreApplication::sendEvent(card,&enter);
                if(!erase->isVisible())return fail();
                shot(panel,"35-album-hover");
            }else if(filter=="已完成"&&!failBackup)shot(panel,"37-finished-hover");
            step=2;
            QTimer::singleShot(0,erase,[&,erase]{sendClick(erase,erase->rect().center());});
        });
        QScopedValueRollback<QString> root(store.dir,failBackup?dir+"/absent":dir);
        poll.start(45);album();poll.stop();
        const bool deleted=accept&&!failBackup;
        return step==5&&store.list().size()==n-int(deleted)&&
               store.get(targetId).work.id.isEmpty()==deleted&&total==credited&&store.total()==credited;
    };
    if(!runCard("制作中",editingId,false)||w.id!=editingId)return 76;
    if(!runCard("已完成",id,true,true)||!displays.contains(id))return 77;
    if(!runCard("已完成",id,true)||displays.contains(id)||w.id!=editingId)return 78;
    if(!runCard("制作中",editingId,true)||active()||board.isVisible())return 79;
    if(QDir(dir+"/snapshots").entryList({"safe-*.beadbackup"},QDir::Files).isEmpty())return 80;
    timeout->stop();
    return ok?0:17;
}
