#include "board.h"
#include "board_tools.h"
#include "strawberry.h"
#include <cmath>
#include <QTest>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <psapi.h>
#endif

// Exercise QWidget dispatch, layout and hit testing with the real rendering code.
// No Q_OBJECT or generated files needed. CTest sets QT_QPA_PLATFORM=offscreen.
#define CHECK(c) do { if(!(c)){qCritical()<<"board_test:"<<__LINE__<<#c;return 1;} } while(0)

namespace {
Work example(int cols,int rows){
    Work w;
    auto& p=w.pattern;
    p.w=cols;p.h=rows;
    p.palette={Qt::transparent,QColor("#77422d"),QColor("#f87589"),QColor("#fff6de"),QColor("#72c6ae")};
    p.target.fill(char(1),cols*rows);
    w.placed.fill(0,cols*rows);
    w.credited.resize(cols*rows);
    return w;
}
void mouse(Board& b,QEvent::Type event,QPointF local,Qt::MouseButton button=Qt::LeftButton,
           Qt::KeyboardModifiers mod=Qt::NoModifier){
    QMouseEvent e(event,local,local+b.pos(),event==QEvent::MouseMove?Qt::NoButton:button,
                  event==QEvent::MouseButtonRelease?Qt::NoButton:button,mod);
    QApplication::sendEvent(&b,&e);
}
void click(Board& b,QPointF pt,Qt::MouseButton button=Qt::LeftButton){
    mouse(b,QEvent::MouseButtonPress,pt,button);
    mouse(b,QEvent::MouseButtonRelease,pt,button);
}
void drag(Board& b,QPointF a,QPointF z,Qt::MouseButton button=Qt::LeftButton,
          Qt::KeyboardModifiers mod=Qt::NoModifier){
    mouse(b,QEvent::MouseButtonPress,a,button,mod);
    mouse(b,QEvent::MouseMove,z,button,mod);
    mouse(b,QEvent::MouseButtonRelease,z,button,mod);
}
void key(Board& b,int k,bool down=true,Qt::KeyboardModifiers mod=Qt::NoModifier,bool repeat=false){
    QKeyEvent e(down?QEvent::KeyPress:QEvent::KeyRelease,k,mod,{},repeat);
    QApplication::sendEvent(&b,&e);
}
void wheel(Board& b,QPointF pt,int delta){
    QWheelEvent e(pt,pt+b.pos(),{},QPoint(0,delta),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
    QApplication::sendEvent(&b,&e);
}
QPointF cell(const Work& w,double x,double y){
    return QPointF(w.boardRect.width()*.5,w.boardRect.height()*.5)+(QPointF(x,y)+QPointF(.5,.5)-w.center)*w.cell;
}
void snapshot(Board& b,const QString& name){
    const auto dir=qEnvironmentVariable("BEAD_TEST_IMAGE_DIR");
    if(!dir.isEmpty())b.grab().save(QDir(dir).filePath(name+".png"));
}

// Opt-in, offscreen measurements. This deliberately excludes the desktop
// compositor, audio device and SQLite. Count a sample only after its actual
// QWidget paint (including the release location) has finished.
class TimedBoard final : public Board {
public:
    void start(QPoint point){
        sample=point;elapsedMs=-1;clock.start();
    }
    double elapsedMs=-1;
private:
    QPoint sample;
    QElapsedTimer clock;
    void paintEvent(QPaintEvent* e) override {
        Board::paintEvent(e);
        if(clock.isValid()&&elapsedMs<0&&e->region().contains(sample))
            elapsedMs=clock.nsecsElapsed()/1.e6;
    }
};
double workingSetMiB(){
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS info{};
    if(GetProcessMemoryInfo(GetCurrentProcess(),&info,sizeof(info)))return info.WorkingSetSize/1048576.;
#endif
    return -1;
}
double p95(QVector<double> values){
    std::sort(values.begin(),values.end());
    return values.at(qCeil(values.size()*.95)-1);
}
int benchmark(const QString& dir){
    CHECK(QDir().mkpath(dir));
    QFile raw(QDir(dir).filePath("board-events.csv"));
    CHECK(raw.open(QIODevice::WriteOnly|QIODevice::Truncate));
    QTextStream csv(&raw);
    csv<<"round,elapsed_ms,input,cell,paint_ms,working_set_mib\n";
    QFile summary(QDir(dir).filePath("board-stats.txt"));
    CHECK(summary.open(QIODevice::WriteOnly|QIODevice::Truncate));
    QTextStream log(&summary);
    TimedBoard b;
    const QRect area(0,0,1280,820);
    auto w=example(512,512);
    for(int i=0;i<w.placed.size();++i){
        w.pattern.target[i]=char(1+(i+i/512)%4);
        if(i%3==0)w.placed[i]=w.pattern.target[i];
    }
    int puts=0;
    b.changed=[&](int,Sound s){if(s==Sound::Place)++puts;};
    b.bind(&w,area);
    b.show();QApplication::processEvents();
    auto frame=b.geometry();
    const auto focus=QRectF(b.rect()).center();
    log<<"Qt "<<qVersion()<<", "<<QGuiApplication::platformName()<<", "<<QSysInfo::currentCpuArchitecture()
       <<", "<<QSysInfo::prettyProductName()<<", DPR "<<b.devicePixelRatioF()<<", frame "
       <<b.width()<<" x "<<b.height()<<", 512 x 512 targets, 4 colors.\n"
       <<"Dispatch to end of board paint. Excludes OS presentation, storage and audio.\n";
    QVector<double> all,working,releases;
    for(int round=1;round<=10;++round){
        QVector<double> frames;
        const auto before=puts;
        bool up=true;
        QElapsedTimer timer;timer.start();
        while(timer.elapsed()<10000){
            const int step=int(frames.size());
            const auto tick=timer.elapsed();
            const char* input=nullptr;
            if(step%7==5 && w.cell>=8){
                const int x=qFloor(w.center.x()),y=qFloor(w.center.y());
                const int index=y*512+x;
                const auto point=cell(w,x,y);
                w.tool.held=w.placed.at(index)?0:1;
                w.tool.color=1;
                input=w.tool.held?"place":"pick";
                b.start(point.toPoint());
                click(b,point);
            }else if(step%4==3){
                input="pan";
                b.start(focus.toPoint());
                drag(b,focus,focus+QPointF(step%8==3?23:-21,step%12==3?-25:16),Qt::MiddleButton);
            }else{
                if(w.cell>=64)up=false;
                if(w.cell<1.22)up=true;
                input=up?"in":"out";
                b.start(focus.toPoint());
                wheel(b,focus,up?120:-120);
            }
            QApplication::processEvents();
            CHECK(b.elapsedMs>=0&&b.geometry()==frame);
            const auto mem=workingSetMiB();
            frames.append(b.elapsedMs);
            if(mem>=0)working.append(mem);
            csv<<round<<','<<tick<<','<<input<<','<<w.cell<<','<<b.elapsedMs<<','<<mem<<'\n';
            const auto wait=tick+16-timer.elapsed();
            if(wait>0)QThread::msleep(ulong(wait));
        }
        all+=frames;
        log<<"Round "<<round<<": "<<timer.elapsed()<<" ms, "<<frames.size()<<" inputs, "
           <<puts-before<<" placements, P95 "<<p95(frames)<<" ms\n";
        log.flush();csv.flush();
    }
    CHECK(puts>0);
    // Independent 200 left-button releases, with a fresh board and one visible
    // target under every click. The first frame can include atlas setup.
    auto empty=example(512,512);
    empty.cell=16;
    empty.tool.color=1;
    b.bind(&empty,area);
    QElapsedTimer timer;timer.start();
    const int before=puts;
    for(int i=0;i<200;++i){
        const auto point=cell(empty,246+i%20,251+i/20);
        empty.tool.held=1;
        mouse(b,QEvent::MouseButtonPress,point);
        QApplication::processEvents();
        b.start(point.toPoint());
        mouse(b,QEvent::MouseButtonRelease,point);
        QApplication::processEvents();
        CHECK(b.elapsedMs>=0&&puts==before+i+1);
        releases.append(b.elapsedMs);
        csv<<"11,"<<timer.elapsed()<<",release,"<<empty.cell<<','<<b.elapsedMs<<','<<workingSetMiB()<<'\n';
    }
    CHECK(empty.count()==200);
    log<<"Overall: "<<all.size()<<" inputs, P95 "<<p95(all)<<" ms\n";
    if(!working.isEmpty())log<<"Working set P95 "<<p95(working)<<" MiB\n";
    log<<"200 releases, P95 "<<p95(releases)<<" ms\n";
    b.bind(nullptr,{});
    return 0;
}

int savedDesktopViewTests(){
    const QRect area(0,0,1448,941);
    Board b;b.reduced=true;
    for(int edge:{24,64,512})for(int notches:{0,1,4,13,28}){
        auto w=edge==24?strawberryMilk():example(edge,edge);
        w.tool={1,1,0,1,1};
        b.bind(&w,area);b.show();QApplication::processEvents();
        CHECK(b.height()<=qFloor(area.height()*.68));
        const auto oldFit=w.cell;
        if(notches)wheel(b,{b.width()*.38,b.height()*.57},120*notches);
        const auto prior=w;
        b.bind(nullptr,{});
        b.bind(&w,area);
        CHECK(w.boardRect==prior.boardRect&&qFuzzyCompare(w.cell,prior.cell));
        CHECK(QLineF(w.center,prior.center).length()<.01);
        b.fit();
        CHECK(qFuzzyCompare(w.cell,oldFit)&&w.placed==prior.placed&&w.tool.held==1);
        b.bind(nullptr,{});
    }
    // Exact frame and off-centre focus captured on the 0.1.5 work surface.
    // Test fitted, zoomed and explicitly resized saves independently.
    for(bool manual:{false,true})for(double saved:{26.0625,31.275,64.}){
        auto w=strawberryMilk();
        const auto prior=w.placed;
        w.boardRect={311,35,676,884};
        if(manual)w.customBoardSize=w.boardRect.size();
        w.cell=saved;
        w.center=saved==26.0625?QPointF(12.,16.):QPointF(11.46540,16.40503);
        const auto center=w.center;
        b.bind(&w,area);
        const double expected=manual||saved==64.?saved:18.40625*(saved/26.0625);
        CHECK(qFuzzyCompare(w.cell,expected)&&QLineF(w.center,center).length()<.01);
        CHECK(w.boardRect.size()==(manual?QSize(676,884):QSize(492,639)));
        CHECK(w.boardRect.center().x()==648&&std::abs(w.boardRect.center().y()-476)<=1);
        const auto restored=w.boardRect;
        b.bind(&w,area);
        CHECK(w.boardRect==restored&&qFuzzyCompare(w.cell,expected)&&w.placed==prior);
        b.bind(nullptr,{});
    }
    auto legacy=example(512,512);
    legacy.boardRect=area;
    legacy.cell=22;legacy.center={321.5,275.5};
    b.bind(&legacy,area);
    CHECK(legacy.cell==22&&QLineF(legacy.center,{321.5,275.5}).length()<.01);
    CHECK(area.contains(b.geometry())&&b.geometry()!=area);
    b.bind(nullptr,{});
    qInfo()<<"desktop geometry, saved zoom, manual sizes and legacy fullscreen recovery passed";
    return 0;
}
int tweezerTrackingTests(){
    // Pick a bead from the first open label row and drag it over the same
    // socket, a neighbour, an occupied cell and an empty part of the plate.
    auto w=milkStudio();
    const int i=21*w.pattern.w+12;
    CHECK(!w.placed.at(i)&&w.pattern.target.at(i)==3&&w.pattern.target.at(i+1)==3);
    w.placed[i]=w.pattern.target[i];w.credited.setBit(i);
    w.pattern.target[i-2]=0;
    w.cell=64;w.center={12.5,21.5};
    Board b;
    b.reduced=true; // deterministic snapshots independent of grip and release time
    b.bind(&w,{0,0,1120,800});
    b.show();QApplication::processEvents();
    const auto frame=b.geometry();
    const auto origin=cell(w,12,21);
    const auto left=origin+QPointF(-20.25,7.5),right=origin+QPointF(20.75,-4.25);
    // Compare opaque pixels at the jaws and the handle separately against
    // a tool painted at the requested pointer. The guide is free to snap.
    auto tracks=[&](QPointF pt){
        auto actual=b.grab().toImage();
        const double dpi=actual.devicePixelRatio();
        QImage expected(actual.size(),QImage::Format_ARGB32_Premultiplied);
        expected.setDevicePixelRatio(dpi);
        expected.fill(Qt::transparent);
        QPainter p(&expected);
        p.setRenderHint(QPainter::Antialiasing);
        BeadArt::toolCursor(p,w,pt,b.size(),false,0.);
        p.end();
        int count[2]{},same[2]{};
        const QPoint start=(pt*dpi).toPoint();
        const auto probe=QRect(start-QPoint(16*dpi,145*dpi),QSize(166*dpi,165*dpi)).intersected(actual.rect());
        for(int y=probe.top();y<=probe.bottom();++y)for(int x=probe.left();x<=probe.right();++x){
            const auto target=expected.pixel(x,y);
            if(qAlpha(target)!=255)continue;
            const auto d=QPoint(x,y)-start;
            const int region=d.manhattanLength()<=13*dpi?0:1;
            const auto pixel=actual.pixel(x,y);
            ++count[region];
            if(std::abs(qRed(pixel)-qRed(target))+std::abs(qGreen(pixel)-qGreen(target))
                    +std::abs(qBlue(pixel)-qBlue(target))<=9)++same[region];
        }
        // Open tweezers have subpixel tips. Only the clamped bead has a
        // fully opaque region at the pointer at every monitor scale.
        const bool ok=(!w.tool.held||(count[0]>50&&same[0]>.92*count[0]))&&
                      count[1]>100&&same[1]>.95*count[1];
        if(!ok){
            qCritical()<<"cursor mismatch"<<pt<<"tip"<<same[0]<<count[0]<<"handle"<<same[1]<<count[1];
            snapshot(b,"follow-failure");
        }
        return ok;
    };
    mouse(b,QEvent::MouseButtonPress,left);
    CHECK(tracks(left));
    mouse(b,QEvent::MouseButtonRelease,left);
    CHECK(w.tool.held==1&&w.tool.color==3&&!w.placed.at(i)&&tracks(left));
    snapshot(b,"follow-left");
    for(const auto pt:{origin+QPointF(-7.25,4.5),origin,origin+QPointF(3.75,-7.25),right}){
        mouse(b,QEvent::MouseMove,pt,Qt::NoButton);
        CHECK(tracks(pt));
    }
    snapshot(b,"follow-right");
    for(double dx:{31.25,32.25,34.5}){
        const auto pt=origin+QPointF(dx,2.);
        mouse(b,QEvent::MouseMove,pt,Qt::NoButton);
        CHECK(tracks(pt));
    }
    snapshot(b,"follow-next");
    // Keep the red conflict cross (drawn over the tool) out of the probe.
    for(auto pt:{cell(w,10,21)+QPointF(22,18),cell(w,12,20)+QPointF(22,18)}){
        mouse(b,QEvent::MouseMove,pt,Qt::NoButton);
        CHECK(tracks(pt));click(b,pt);
        CHECK(w.tool.held==1&&!w.placed.at(i));
    }
    snapshot(b,"follow-blocked");
    const auto release=origin+QPointF(33.25,-1.5);
    mouse(b,QEvent::MouseButtonPress,release);
    CHECK(tracks(release));
    mouse(b,QEvent::MouseButtonRelease,release);
    CHECK(!w.placed.at(i)&&w.placed.at(i+1)==3&&!w.tool.held&&b.geometry()==frame);
    b.undo();
    CHECK(w.tool.held==1&&!w.placed.at(i+1));
    b.bind(nullptr,{});
    qInfo()<<"continuous tweezer and held bead tracking, blocked cells and click placement passed";
    return 0;
}
int penOrientationTests(){
    auto w=example(20,20);
    w.cell=24;
    // Translate every cursor to a common origin so the pixels can be
    // compared independently of the board clipping the far end of the pen.
    auto render=[&](QPointF point,bool pressed){
        QImage ink(320,320,QImage::Format_ARGB32_Premultiplied);
        ink.fill(Qt::transparent);
        QPainter p(&ink);
        p.translate(QPointF(160,160)-point);
        BeadArt::toolCursor(p,w,point,{480,400},pressed,pressed?.5:0.);
        p.end();
        return ink;
    };
    for(int held:{0,5})for(bool pressed:{false,true}){
        w.tool={8,3,0,2,held};
        const auto center=render({240,200},pressed);
        CHECK(qAlpha(center.pixel(184,176))>0);
        for(int x:{30,339,341,430})for(int y:{30,304,306,350}){
            w.tool.dir=(w.tool.dir+1)%4;
            CHECK(render({double(x),double(y)},pressed)==center);
        }
    }
    w.cell=64;
    const auto corner=render({455,375},false);
    CHECK(qAlpha(corner.pixel(174,169))>0);
    return 0;
}
int materialTests(){
    auto work=strawberryMilk();
    const auto full=strawberryMilk(true);
    CHECK(work.pattern.target==full.pattern.target&&work.count()<full.count()&&full.full());
    const auto before=work.placed;
    Board b;
    b.bind(&work,{0,0,1474,941});
    b.show();QApplication::processEvents();b.cancelGesture();
    CHECK(b.height()==qFloor(941*.68)&&b.width()<=1474*.68);
    snapshot(b,"milk-half");
    const auto stageFrame=b.geometry();
    CHECK(b.geometry()==stageFrame&&work.placed==before);
    wheel(b,cell(work,11,12),120*10);
    CHECK(b.geometry()==stageFrame);
    b.cancelGesture();
    snapshot(b,"milk-close");
    b.fit();
    drag(b,{19,19},{87,89});
    const auto custom=b.geometry();
    b.bind(&work,{0,0,1474,941});
    CHECK(b.geometry()==custom);
    auto unframed=renderLooseBeads(work.pattern,{},960);
    auto partial=renderLooseBeads(work.pattern,work.placed,960);
    auto tight=renderLooseBeads(work.pattern,{},960,true);
    CHECK(unframed.size()==QSize(720,960)&&tight.height()==960);
    CHECK(unframed.pixelColor(5,5).alpha()==0);
    CHECK(unframed.pixelColor(10*30+15,26*30+15).alpha()<12);
    CHECK(unframed.pixelColor(10*30+26,26*30+15).alpha()>235);
    CHECK(partial.pixelColor(10*30+26,26*30+15).alpha()==0);
    CHECK(work.placed==before);
    auto dir=qEnvironmentVariable("BEAD_TEST_IMAGE_DIR");
    if(!dir.isEmpty()){
        CHECK(unframed.save(QDir(dir).filePath("milk-free.png")));
        CHECK(tight.save(QDir(dir).filePath("milk-tight.png")));
        CHECK(renderBeads(work.pattern,{},780,false).save(QDir(dir).filePath("milk-complete.png")));
        CHECK(renderLooseBeads(work.pattern,{},256).save(QDir(dir).filePath("milk-small.png")));
    }
    auto studio=milkStudio();
    const auto whole=milkStudio(true);
    CHECK(studio.pattern.target==whole.pattern.target&&whole.full());
    CHECK(studio.count()==241&&whole.goal()==410&&studio.credited.count(true)==241);
    CHECK(studio.pattern.palette.size()==65&&studio.pattern.palette[1]==QColor("#682c0d"));
    for(int i=0;i<studio.placed.size();++i)
        CHECK(!studio.placed.at(i)||studio.placed.at(i)==studio.pattern.target.at(i));
    b.bind(&studio,{0,0,1450,941});
    b.cancelGesture();
    snapshot(b,"studio-half");
    if(!dir.isEmpty()){
        CHECK(renderLooseBeads(whole.pattern,whole.placed,960).save(QDir(dir).filePath("studio-free.png")));
        CHECK(renderBeads(whole.pattern,whole.placed,880,false).save(QDir(dir).filePath("studio-complete.png")));
    }
    // An unfilled socket in the pink label must still be interactive.
    studio.tool={1,1,0,3,1};b.refresh();
    const auto label=cell(studio,12,22);
    click(b,label);
    CHECK(studio.count()==242&&studio.placed[22*25+12]==3);
    b.undo();
    CHECK(studio.count()==241&&studio.placed[22*25+12]==0);
    b.bind(nullptr,{});
    return 0;
}

int frameAndGuideTests(){
    Board b;
    b.reduced=true;
    const QRect area(35,45,1280,870);
    Work w;
    w.pattern=strawberryMilk().pattern;
    CHECK(w.pattern.target.size()==24*32&&w.goal()==416);
    const auto target=w.pattern.target;
    const auto palette=w.pattern.palette;
    w.tool={1,1,0,1,1};
    b.bind(&w,area);b.show();QApplication::processEvents();
    auto frame=b.geometry();
    CHECK(frame.height()<=qRound(area.height()*.68)+1&&w.customBoardSize.isEmpty());
    CHECK(qAbs(w.center.x()-12)<.01&&qAbs(w.center.y()-16)<.01);
    for(int x:{-1,1})for(int y:{-1,1}){
        const auto corner=[&](int sx,int sy){return QPointF(sx<0?19:b.width()-19,sy<0?19:b.height()-19);};
        const auto start=corner(x,y);
        const auto anchor=corner(-x,-y)+b.pos();
        mouse(b,QEvent::MouseMove,start,Qt::NoButton);
        CHECK(b.cursor().shape()==(x==y?Qt::SizeFDiagCursor:Qt::SizeBDiagCursor));
        mouse(b,QEvent::MouseButtonPress,start);
        CHECK(!b.canImport());
        mouse(b,QEvent::MouseMove,start+QPointF(47*x,32*y));
        mouse(b,QEvent::MouseButtonRelease,corner(x,y));
        CHECK(b.geometry().size()==frame.size()+QSize(47,32));
        CHECK(w.customBoardSize==b.size()&&corner(-x,-y)+b.pos()==anchor);
        CHECK(w.center==QPointF(12,16)&&w.count()==0&&w.tool.held==1);
        const auto custom=b.geometry();
        b.bind(&w,area);CHECK(b.geometry()==custom&&b.canImport());
        wheel(b,QRectF(b.rect()).center(),120*5);
        CHECK(b.geometry()==custom);
        b.fit();CHECK(b.geometry()==custom);
        mouse(b,QEvent::MouseButtonDblClick,corner(x,y),Qt::LeftButton);
        CHECK(b.geometry().size()==frame.size()&&w.customBoardSize.isEmpty());
    }
    // A custom frame is bounded on a small screen, then recovers its requested
    // dimensions. Its geometry remains independent from zoom and pan.
    const auto edge=QPointF(b.width()-18,b.height()-18);
    drag(b,edge,edge+QPointF(154,92));
    auto preferred=w.customBoardSize;
    b.setArea({-450,15,385,435});
    CHECK(w.customBoardSize==preferred&&QRect(-450,15,385,435).contains(w.boardRect));
    b.setArea(area);
    CHECK(b.size()==preferred&&area.contains(w.boardRect));
    const auto now=QPointF(b.width()-19,b.height()-19);
    drag(b,now,now-QPointF(3000,3000));
    CHECK(b.width()>=180&&b.height()>=180&&w.tool.held==1);
    mouse(b,QEvent::MouseButtonDblClick,{19,19},Qt::LeftButton);
    b.setArea({0,0,1600,1060});
    CHECK(b.height()>frame.height()&&w.customBoardSize.isEmpty());
    const auto original=b.grab().toImage();
    auto blueAt=[&](const QImage& image,QPointF pos){
        const auto scaled=pos*image.devicePixelRatio();
        int count=0;
        for(int dx=-4;dx<=4;++dx)for(int dy=-4;dy<=4;++dy){
            auto c=image.pixelColor(scaled.toPoint()+QPoint(dx,dy));
            if(c.blue()>c.red()+40&&c.green()>c.red()+25)++count;
        }
        return count;
    };
    auto white=cell(w,9,7),cream=cell(w,10,7);
    CHECK(target.at(7*24+9)==1&&target.at(7*24+10)==2);
    CHECK(blueAt(original,white)>0&&blueAt(original,cream)==0);
    w.tool.color=2;b.refresh();
    const auto switched=b.grab().toImage();
    CHECK(blueAt(switched,white)==0&&blueAt(switched,cream)>0);
    snapshot(b,"guide-ivory");
    w.tool.color=1;b.refresh();
    click(b,white);
    b.cancelGesture();
    const auto placed=b.grab().toImage();
    CHECK(w.placed[7*24+9]==1&&blueAt(placed,white)==0);
    CHECK(blueAt(placed,cell(w,11,7))>0&&w.tool.held==0);
    snapshot(b,"guide-white");
    b.undo();CHECK(b.grab().toImage()==original);
    CHECK(target==w.pattern.target&&palette==w.pattern.palette);
    mouse(b,QEvent::MouseMove,white,Qt::NoButton);
    snapshot(b,"guide-tweezers");
    if(!qEnvironmentVariableIsEmpty("BEAD_TEST_IMAGE_DIR")){
        b.reduced=false;
        click(b,white);
        QTest::qWait(52);
        snapshot(b,"guide-release");
        click(b,white);
        QTest::qWait(40);
        snapshot(b,"guide-grab");
        CHECK(w.tool.held==1&&w.count()==0);
        b.reduced=true;
        b.cancelGesture();
        w.tool.color=2;b.refresh();
        click(b,cream);w.tool.held=1;
        click(b,cell(w,10,8));
        w.tool.color=1;w.tool.held=1;b.refresh();
        mouse(b,QEvent::MouseMove,cream,Qt::NoButton);
        snapshot(b,"guide-blocked");
        b.cancelGesture();
        snapshot(b,"guide-milk");
        auto size=b.size();
        drag(b,{19,19},{147,147});
        CHECK(b.width()==size.width()-128&&b.height()==size.height()-128);
        b.cancelGesture();
        snapshot(b,"guide-resized");
    }
    auto many=example(512,512);
    many.pattern.target.fill(2);
    many.pattern.target[256*512+256]=1;
    many.tool={1,1,0,1,1};
    b.bind(&many,{0,0,650,390});
    CHECK(many.cell<1&&blueAt(b.grab().toImage(),cell(many,256,256))>0);
    many.tool.color=3;b.refresh();
    CHECK(blueAt(b.grab().toImage(),cell(many,256,256))==0);
    many.tool.color=1;b.refresh();
    snapshot(b,"guide-mini");
    const auto unchanged=b.geometry();
    QTest::keyClick(&b,Qt::Key_N);
    CHECK(b.geometry()==unchanged&&many.cell>=18);
    CHECK(QLineF(cell(many,256,256),QPointF(b.width()*.5,b.height()*.5)).length()<1);
    CHECK(many.tool.held==1&&many.count()==0);
    snapshot(b,"guide-locate");
    click(b,cell(many,256,256));
    CHECK(many.placed.at(256*512+256)==1);
    b.fit();const double full=many.cell;
    QTest::keyClick(&b,Qt::Key_N);
    CHECK(many.cell==full&&b.geometry()==unchanged&&many.count()==1);
    b.bind(nullptr,{});
    qInfo()<<"four resize grips, persistent frame, adaptive reset, white/ivory and subpixel guides passed";
    return 0;
}

int finishingUiTests(){
    // Use actual placed colours, including a deliberate mismatch. Comparing
    // against the target rather than the player's work must fail this test.
    auto w=milkStudio(true);
    w.placed[16*w.pattern.w+12]=char(5);
    w.tool={8,2,1,3,4};
    const auto placed=w.placed,targets=w.pattern.target;
    const auto palette=w.pattern.palette;
    const auto credited=w.credited;
    const auto count=w.count();
    CHECK(w.full()&&placed!=targets);
    const QRect area(0,0,1280,960);
    Board b;
    b.reduced=true;
    int lifts=0,credits=0,changes=0;
    b.lift=[&]{++lifts;};
    b.changed=[&](int n,Sound){credits+=n;++changes;};
    auto intact=[&]{
        return w.placed==placed&&w.pattern.target==targets&&w.pattern.palette==palette
            &&w.credited==credited&&w.count()==count&&w.full()&&!credits
            &&w.tool.cap==8&&w.tool.tip==2&&w.tool.dir==1&&w.tool.color==3&&w.tool.held==4;
    };
    // Recreate the binding from a value snapshot, discarding any transient
    // pointer capture, cached heat map and button state in the old session.
    auto resume=[&](Work saved){
        b.bind(nullptr,{});
        w=std::move(saved);
        b.bind(&w,area);b.show();QApplication::processEvents();b.cancelGesture();
    };
    resume(w);
    auto compare=b.findChild<QPushButton*>("compareBefore");
    auto take=b.findChild<QPushButton*>("takePiece");
    CHECK(compare&&take);
    auto hidden=[&]{return !compare->isVisible()&&!take->isVisible();};
    auto accessible=[&]{
        return compare->isVisible()&&take->isVisible()&&compare->isEnabled()&&take->isEnabled()
            &&b.rect().contains(compare->geometry())&&b.rect().contains(take->geometry())
            &&!compare->geometry().intersects(take->geometry());
    };
    // Only compare a patch of beads in the middle. A highlight on a pressed
    // button or the instruction text must not count as a comparison.
    auto middle=[&]{
        const auto image=b.grab().toImage();
        const int side=qRound(w.cell*6*image.devicePixelRatio());
        QRect patch(0,0,side,side);patch.moveCenter(image.rect().center());
        return image.copy(patch);
    };
    const auto initialFrame=b.geometry();
    const auto unheated=middle();
    CHECK(!unheated.isNull()&&hidden());
    w.stage=Stage::Covering;b.refresh();
    CHECK(hidden()&&w.paper==0&&w.peel==0&&!b.canImport());
    snapshot(b,"finish-cover-start");
    auto sheet=[&](double from,double to){
        const QPointF start=cell(w,-.5,-.5);
        const QPointF span(w.cell*w.pattern.w,0);
        drag(b,start+span*from,start+span*to);
    };
    sheet(0,.4);
    CHECK(w.stage==Stage::Covering&&std::abs(w.paper-.4)<.01&&hidden());
    snapshot(b,"finish-cover-partial");
    const double covered=w.paper;
    resume(w);
    CHECK(w.stage==Stage::Covering&&w.paper==covered&&hidden()&&intact());
    sheet(covered,1.);
    CHECK(w.stage==Stage::Heating&&w.paper==1&&hidden()&&w.heat.size()==placed.size());
    CHECK(w.heat.count(char(0))==w.heat.size());
    snapshot(b,"finish-iron-start");
    // One stroke along the left side heats the intervening beads, not the
    // right half, the transparent margin or the gaps around the sparkles.
    drag(b,cell(w,7,3),cell(w,7,30));
    CHECK(w.stage==Stage::Heating&&quint8(w.heat.at(18*w.pattern.w+7))>=220);
    CHECK(w.placed.at(18*w.pattern.w+17)&&w.heat.at(18*w.pattern.w+17)==0);
    for(int i=0;i<w.heat.size();++i)if(!placed.at(i))CHECK(!w.heat.at(i));
    CHECK(hidden()&&intact()&&!lifts);
    mouse(b,QEvent::MouseMove,cell(w,7,18),Qt::NoButton);
    snapshot(b,"finish-half");
    const auto halfway=w;
    // Match the return-to-editing transition used by Studio::finish.
    w.stage=Stage::Editing;w.paper=w.peel=0;w.heat.fill(0);
    b.refresh();b.cancelGesture();
    CHECK(b.canImport()&&hidden()&&intact()&&middle()==unheated&&!lifts);
    resume(halfway);
    CHECK(w.stage==Stage::Heating&&w.heat==halfway.heat&&hidden()&&intact());
    for(int x=0;x<w.pattern.w&&w.stage==Stage::Heating;++x)
        drag(b,cell(w,x,0),cell(w,x,w.pattern.h-1));
    CHECK(w.stage==Stage::Peeling&&w.peel==0&&hidden()&&!lifts);
    for(int i=0;i<w.heat.size();++i)
        CHECK(quint8(w.heat.at(i))==(placed.at(i)?255:0));
    snapshot(b,"finish-peel-start");
    sheet(0,.45);
    CHECK(w.stage==Stage::Peeling&&std::abs(w.peel-.45)<.01&&hidden());
    snapshot(b,"finish-peel-partial");
    const double peeled=w.peel;
    const auto heat=w.heat;
    resume(w);
    CHECK(w.stage==Stage::Peeling&&w.peel==peeled&&w.heat==heat&&intact());
    sheet(peeled,1.);
    QApplication::processEvents();b.cancelGesture();
    CHECK(w.stage==Stage::Lifting&&w.peel==1&&accessible()&&b.geometry()==initialFrame);
    const auto fused=middle();
    CHECK(fused!=unheated&&intact()&&!lifts);
    snapshot(b,"finish-lift");
    const auto center=w.center;
    const double scale=w.cell;
    const auto commits=changes;
    auto unchanged=[&]{
        return w.stage==Stage::Lifting&&intact()&&w.heat==heat&&w.paper==1&&w.peel==1
            &&w.center==center&&w.cell==scale&&b.geometry()==initialFrame&&changes==commits&&!lifts;
    };
    QTest::mousePress(compare,Qt::LeftButton);
    CHECK(unchanged()&&middle()==unheated);
    snapshot(b,"finish-before");
    QTest::mouseRelease(compare,Qt::LeftButton);
    CHECK(unchanged()&&middle()==fused);
    // A new session always opens on the finished side of the comparison.
    resume(w);
    CHECK(unchanged()&&accessible()&&middle()==fused);
    w.customBoardSize=QSize(180,180);
    resume(w);
    CHECK(b.size()==QSize(180,180)&&accessible()&&intact());
    snapshot(b,"finish-small");
    const auto smallFused=middle();
    QTest::mousePress(compare,Qt::LeftButton);
    CHECK(middle()!=smallFused&&w.stage==Stage::Lifting&&intact());
    QTest::mouseRelease(compare,Qt::LeftButton);
    CHECK(middle()==smallFused&&!lifts&&changes==commits);
    QTest::mouseClick(take,Qt::LeftButton);
    QApplication::processEvents();
    CHECK(lifts==1&&intact()&&w.heat==heat);
    b.bind(nullptr,{});
    CHECK(hidden());

    // Clicking the prompt is safe. The caption and tab both start a drag.
    auto rectangle=example(26,26);
    rectangle.placed=rectangle.pattern.target;
    rectangle.stage=Stage::Covering;
    rectangle.customBoardSize=QSize(510,510);
    b.bind(&rectangle,area);b.show();QApplication::processEvents();
    auto corner=cell(rectangle,-.5,-.5);
    auto text=corner+QPointF(112,14);
    click(b,text);
    CHECK(rectangle.stage==Stage::Covering&&rectangle.paper==0.);
    drag(b,text,{b.width()-25.,text.y()});
    CHECK(rectangle.stage==Stage::Heating);
    // Leave a single strip just below the required heat level.
    rectangle.heat.fill(char(255));
    for(int y=0;y<26;y++)rectangle.heat[y*26+18]=char(219);
    b.bind(&rectangle,area);b.cancelGesture();
    CHECK(rectangle.stage==Stage::Heating);
    snapshot(b,"finish-misses");
    drag(b,cell(rectangle,18,0),cell(rectangle,18,25));
    CHECK(rectangle.stage==Stage::Peeling);
    drag(b,text,{b.width()-25.,text.y()});
    CHECK(rectangle.stage==Stage::Lifting&&accessible());
    CHECK(compare->y()>=qFloor(cell(rectangle,0,25.5).y())&&take->y()==compare->y());
    snapshot(b,"finish-edge-to-edge");
    // Extremely tall imports need a usable paper track and hot area at fit.
    auto strip=example(1,512);
    strip.placed=strip.pattern.target;
    strip.stage=Stage::Covering;strip.customBoardSize={180,180};
    b.bind(&strip,area);b.show();QApplication::processEvents();
    snapshot(b,"finish-strip");
    drag(b,{32,35},{155,35});
    CHECK(strip.stage==Stage::Heating);
    drag(b,{94,25},{94,155});
    CHECK(strip.stage==Stage::Peeling);
    drag(b,{32,35},{155,35});
    CHECK(strip.stage==Stage::Lifting&&accessible());
    b.bind(nullptr,{});
    qInfo()<<"finish UI: paper, local heat, resume, peel, compare, compact layout and lift passed";
    return 0;
}

int strokeTests(){
    auto w=example(18,16);
    w.placed=w.pattern.target;
    const int index=7*18+6;
    for(int k=0;k<3;++k)w.placed[index+k]=0;
    w.tool={8,3,0,2,3};
    Board b;
    int lifts=0,credited=0;
    QVector<Sound> cues;
    b.lift=[&]{++lifts;};
    b.changed=[&](int n,Sound cue){credited+=n;cues.append(cue);};
    b.bind(&w,QRect(0,0,1280,800));
    b.show();QApplication::processEvents();
    const auto frame=b.geometry();
    auto at=cell(w,6,7);
    wheel(b,at,120*10);
    CHECK(b.geometry()==frame&&w.cell==64);
    at=cell(w,6,7);
    click(b,cell(w,7,7)); // blocked by a neighbour
    CHECK(cues.isEmpty()&&w.tool.held==3&&!w.full());
    click(b,at);
    CHECK(w.full()&&cues==QVector<Sound>{Sound::Place}&&credited==3&&lifts==0);
    // The last stroke is an ordinary edit and may be undone during its bounce.
    b.undo();
    CHECK(w.tool.held==3&&w.placed[index]==0&&w.placed[index+2]==0);
    click(b,at);
    CHECK(w.full()&&w.tool.held==0&&credited==3&&cues.size()==3&&lifts==0);
    CHECK(w.placed[index]==2&&w.pattern.target[index]==1);
    snapshot(b,"contact");
    QTest::qWait(42);
    snapshot(b,"bounce");
    QTest::qWait(135);
    const auto settled=b.grab().toImage();
    snapshot(b,"settled");
    b.reduced=true;
    b.undo();click(b,at);
    CHECK(b.grab().toImage()==settled);
    CHECK(cues.size()==5&&cues.last()==Sound::Place&&credited==3&&lifts==0);
    b.inspect();
    CHECK(b.geometry()==frame&&QRectF(b.rect()).contains(cell(w,6,7)));
    w.stage=Stage::Covering;b.refresh();
    CHECK(b.geometry()==frame&&!b.canImport());
    for(auto stage:{Stage::Heating,Stage::Peeling,Stage::Lifting}){
        b.advanceFinish();
        CHECK(w.stage==stage&&lifts==0&&b.geometry()==frame);
    }
    mouse(b,QEvent::MouseMove,cell(w,6,7),Qt::NoButton);
    snapshot(b,"lift");
    b.advanceFinish();
    CHECK(lifts==1&&w.stage==Stage::Lifting);
    b.bind(nullptr,{});
    return 0;
}

// Use a separate window, without a store, to exercise view changes and keep
// one trace row per input when collecting release evidence.
int viewportTests(){
    Board b;
    b.reduced=true;
    int edits=0,hints=0;
    b.changed=[&](int,Sound){++edits;};
    b.hint=[&](const QString&){++hints;};
    QFile trace;
    auto dir=qEnvironmentVariable("BEAD_TEST_IMAGE_DIR");
    if(!dir.isEmpty()){
        trace.setFileName(QDir(dir).filePath("fixed-frame.csv"));
        CHECK(trace.open(QIODevice::WriteOnly|QIODevice::Truncate));
        trace.write("columns,rows,input,x,y,width,height,cell,cx,cy\n");
    }
    const QRect area(40,15,1280,820);
    int samples=0;
    for(const auto size:{QSize(147,83),QSize(83,147),QSize(512,512),QSize(1,512)}){
        const int cols=size.width(),rows=size.height();
        auto w=example(cols,rows);
        w.tool={8,1,0,1,8};
        const auto target=w.pattern.target;
        b.bind(&w,area);
        b.show();QApplication::processEvents();
        CHECK(b.canImport());
        auto frame=b.geometry();
        const double minimum=w.cell;
        auto middle=QRectF(b.rect()).center();
        auto steady=[&](const char* input){
            ++samples;
            const auto current=b.geometry();
            if(trace.isOpen()){
                auto line=QString("%1,%2,%3,%4,%5,%6,%7,%8,%9,%10\n")
                        .arg(cols).arg(rows).arg(input).arg(current.x()).arg(current.y())
                        .arg(current.width()).arg(current.height()).arg(w.cell).arg(w.center.x()).arg(w.center.y());
                trace.write(line.toUtf8());
            }
            return current==frame && w.boardRect==frame && area.contains(frame);
        };
        auto centered=[&]{
            const auto start=cell(w,-.5,-.5),end=cell(w,cols-.5,rows-.5);
            return qFuzzyCompare(w.cell,minimum) && QLineF((start+end)*.5,middle).length()<.01
                  && start.x()>=24.99 &&start.y()>=24.99&&end.x()<=b.width()-24.99&&end.y()<=b.height()-24.99;
        };
        CHECK(steady("bind")&&centered()&&minimum<8);
        int warnings=hints;
        click(b,middle);
        CHECK(hints==warnings+1&&w.count()==0&&w.tool.held==8);
        for(int n=0;n<20;++n){
            QPointF cornerPos=cell(w,(n&1)?cols-1:0,(n&2)?rows-1:0);
            wheel(b,cornerPos,120);
            CHECK(steady("wheel-in"));
            CHECK(QLineF(cornerPos,cell(w,(n&1)?cols-1:0,(n&2)?rows-1:0)).length()<=1);
            wheel(b,middle,120*45);
            CHECK(steady("wheel-max")&&w.cell==64);
            wheel(b,middle,120);
            CHECK(steady("wheel-at-max")&&w.cell==64);
            drag(b,middle,middle+QPointF(70,-51),Qt::MiddleButton);
            CHECK(steady("pan"));
            drag(b,middle,middle+QPointF(-48,79),Qt::LeftButton,Qt::AltModifier);
            CHECK(steady("alt-pan"));
            wheel(b,middle,-120*50);
            CHECK(steady("wheel-min")&&centered());
            wheel(b,middle,-120);
            CHECK(steady("wheel-at-min")&&centered());
        }
        CHECK(w.tool.held==8&&w.count()==0&&w.pattern.target==target);
        auto eye=cell(w,int(cols*.37),int(rows*.61));
        QWheelEvent pixel(eye,eye+b.pos(),QPoint(0,15),{},Qt::NoButton,Qt::NoModifier,Qt::ScrollUpdate,false);
        QApplication::sendEvent(&b,&pixel);
        CHECK(steady("touchpad")&&std::abs(w.cell-minimum*std::pow(1.2,.25))<1e-5);
        CHECK(QLineF(eye,cell(w,int(cols*.37),int(rows*.61))).length()<=1);
        wheel(b,eye,120*30);
        CHECK(steady("wheel-detail"));
        const auto saved=w.center;
        const double zoom=w.cell;
        key(b,Qt::Key_Space);
        CHECK(!b.canImport());
        wheel(b,middle,120);click(b,middle);
        CHECK(steady("overview")&&w.cell==zoom&&w.center==saved&&w.count()==0);
        if(cols==512)snapshot(b,"overview");
        key(b,Qt::Key_Space,false);
        CHECK(steady("return")&&b.canImport()&&w.cell==zoom&&w.center==saved);
        mouse(b,QEvent::MouseButtonDblClick,middle,Qt::MiddleButton);
        CHECK(steady("reset")&&centered());
        if(cols==1){
            drag(b,{30,middle.y()},{60,middle.y()+24});
            CHECK(steady("blank")&&centered());
        }
        wheel(b,middle,120*50);
        CHECK(steady("zoom")&&w.cell==64);
        for(auto corner:{QPoint(0,0),QPoint(cols-1,0),QPoint(cols-1,rows-1),QPoint(0,rows-1)}){
            auto end=middle+QPointF(corner.x()?-40000:40000,corner.y()?-40000:40000);
            drag(b,middle,end,Qt::MiddleButton);
            auto at=cell(w,corner.x(),corner.y());
            CHECK(steady("pan-corner")&&b.rect().contains(at.toPoint()));
            int i=corner.x()+corner.y()*cols;
            click(b,at);CHECK(w.placed.at(i)==1&&w.tool.held==7);
            b.undo();CHECK(w.placed.at(i)==0&&w.tool.held==8);
            CHECK(w.credited.at(i)&&w.pattern.target==target);
        }
        auto last=w.center;
        mouse(b,QEvent::MouseButtonPress,middle,Qt::MiddleButton);
        CHECK(!b.canImport());
        QEvent out(QEvent::WindowDeactivate);
        QApplication::sendEvent(&b,&out);
        mouse(b,QEvent::MouseMove,middle+QPointF(-70,60),Qt::MiddleButton);
        CHECK(steady("lost-focus")&&w.center==last);
        drag(b,{14,42},{47,65});
        CHECK(b.geometry()==frame.translated(33,23)&&w.boardRect==b.geometry()&&w.center==last);
        frame=b.geometry();
        b.fit();
        CHECK(steady("fit")&&centered());
        b.inspect();
        CHECK(steady("inspect")&&w.cell>=8&&b.rect().contains(cell(w,0,0).toPoint()));
        if(cols>1){
            w.tool={8,2,0,2,8};b.refresh();
            const int edge=qCeil((b.width()-50)/w.cell-.5);
            auto right=cell(w,edge-1,3);
            click(b,right);
            CHECK(w.count()==0&&w.tool.held==8);
            click(b,{b.width()-19.,middle.y()});
            CHECK(w.count()==0&&w.tool.held==8);
            // First tip is at column 15, crossing the 16-cell tile boundary.
            wheel(b,cell(w,15,2),240);
            drag(b,cell(w,15,2),middle,Qt::MiddleButton);
            CHECK(steady("zoom-seam"));
            click(b,cell(w,15,2));CHECK(w.placed[2*cols+15]==2&&w.placed[2*cols+16]==2);
            b.undo();CHECK(w.count()==0&&w.tool.held==8);
        }
        w.boardRect=area;
        w.center=QPointF(cols*.62,rows*.59);
        w.cell=28;
        auto prev=w.center;
        b.bind(&w,area);
        CHECK(area.contains(b.geometry())&&b.width()<area.width()&&b.height()<area.height());
        CHECK(w.cell==28&&std::abs(w.center.y()-prev.y())<.01);
        const auto restored=w.boardRect,newArea=QRect(-1560,-120,1060,725);
        b.bind(&w,area);CHECK(w.boardRect==restored);
        b.setArea(newArea);
        CHECK(newArea.contains(b.geometry())&&w.boardRect==b.geometry());
        CHECK(w.pattern.target==target&&w.tool.held==8&&w.cell==28);
        b.bind(nullptr,{});
    }
    CHECK(edits==38);
    qInfo()<<"fixed-frame verification:"<<samples<<"positions checked, all unchanged";
    return 0;
}
}

int main(int argc,char** argv) {
    QApplication app(argc,argv);
#ifdef Q_OS_WIN
    if(app.platformName()=="offscreen"){
        for(auto file:{"msyh.ttc","msyhbd.ttc"})
            QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR")+"/Fonts/"+file);
    }
    app.setFont(QFont("Microsoft YaHei UI",10));
#endif
    const auto perf=qEnvironmentVariable("BEAD_BOARD_BENCH_DIR");
    if(!perf.isEmpty())return benchmark(perf);
    CHECK(viewportTests()==0);
    CHECK(savedDesktopViewTests()==0);
    CHECK(tweezerTrackingTests()==0);
    CHECK(penOrientationTests()==0);
    CHECK(materialTests()==0);
    CHECK(frameAndGuideTests()==0);
    CHECK(strokeTests()==0);
    CHECK(finishingUiTests()==0);
    Board b;
    b.reduced=true;
    const QRect area(0,0,1120,800);
    auto w=example(18,19);
    auto& t=w.tool;
    w.pattern.target[0]=0;
    w.pattern.target[5]=0;
    auto target=w.pattern.target;
    int total=0,commits=0;
    b.changed=[&](int credits,Sound){total+=credits;commits++;};
    b.bind(&w,area);
    b.show();QApplication::processEvents();
    auto at=[&](int x,int y=0){return cell(w,x,y);};
    t.color=2;t.held=1;b.refresh();
    click(b,at(0));
    click(b,at(5));
    drag(b,at(1),at(2));
    drag(b,at(1),{-50,20});
    CHECK(total==0&&commits==0&&t.held==1);
    mouse(b,QEvent::MouseButtonPress,at(1));
    QFocusEvent lost(QEvent::FocusOut);
    QApplication::sendEvent(&b,&lost);
    mouse(b,QEvent::MouseButtonRelease,at(1));
    CHECK(total==0&&t.held==1);
    click(b,at(1));
    CHECK(w.placed.at(1)==2&&w.pattern.target==target&&t.held==0&&total==1&&w.credited.at(1));
    click(b,at(1));
    CHECK(t.held==1&&t.color==2&&w.placed.at(1)==0);
    click(b,at(1));
    CHECK(total==1);
    key(b,Qt::Key_Z,true,Qt::ControlModifier);
    CHECK(w.placed.at(1)==0&&total==1&&t.held==1);
    b.undo();
    CHECK(w.placed.at(1)==2&&total==1&&t.held==0&&w.credited.at(1));
    t={8,4,0,4,8};b.refresh();
    click(b,at(1));
    click(b,at(2));
    click(b,at(16));
    CHECK(w.count()==1&&t.held==8);
    key(b,Qt::Key_R);
    key(b,Qt::Key_R,true,Qt::NoModifier,true);
    CHECK(t.dir==1);
    click(b,at(2));
    CHECK(total==5&&w.count()==5&&t.held==4&&w.placed.at(2+18*3)==4);
    t.tip=1;b.undo();
    CHECK(w.count()==1&&t.tip==1&&t.held==0&&total==5&&w.credited.count(true)==5);
    t={8,6,1,2,3};b.refresh();
    click(b,at(2));
    CHECK(w.count()==4&&t.held==0&&total==5&&w.placed.at(2+18*3)==0);
    b.undo();
    CHECK(w.count()==1&&t.held==3&&t.color==2);
    click(b,at(1),Qt::RightButton);
    CHECK(w.count()==1&&t.held==0);
    CHECK(w.pattern.target==target);

    auto big=example(512,512);
    big.tool={8,1,0,1,3};
    b.bind(&big,area);
    auto center=cell(big,255,255);
    CHECK(big.cell<8);
    click(b,center);CHECK(big.count()==0&&big.tool.held==3);
    auto before=big.cell;
    wheel(b,center,120);
    CHECK(std::abs(big.cell-before*1.2)<1e-5);
    wheel(b,cell(big,255,255),120*13);
    CHECK(big.cell>8&&area.contains(b.geometry()));
    auto focus=cell(big,259,260)+QPointF(1.5,-.25);
    const auto anchor=focus+b.pos(),offset=focus-cell(big,259,260);
    before=big.cell;
    wheel(b,focus,60);
    CHECK(QLineF(anchor,cell(big,259,260)+b.pos()+offset*(big.cell/before)).length()<=1);
    before=big.cell;
    key(b,Qt::Key_Space);
    click(b,cell(big,255,255));wheel(b,focus,120);
    CHECK(big.count()==0&&big.cell==before);
    key(b,Qt::Key_Space,false);
    click(b,cell(big,255,255));
    CHECK(big.placed.at(255+255*512)==1);
    b.fit();CHECK(big.cell<8);
    b.inspect();CHECK(big.cell>=8);
    click(b,cell(big,0,0));CHECK(big.placed.at(0)==1);
    big.center={410.5,375.5};
    b.bind(&big,{0,0,620,480});
    CHECK(QLineF(big.center,{410.5,375.5}).length()<.01);
    CHECK(!b.grab().isNull());

    auto f=example(18,19);
    f.placed=f.pattern.target;
    f.stage=Stage::Covering;
    b.bind(&f,area);
    auto a=cell(f,-.5,-.5);
    auto across=QPointF(f.cell*18,0);
    drag(b,a,a+across*.4);
    CHECK(f.paper>.39&&f.paper<.41&&f.stage==Stage::Covering);
    snapshot(b,"cover");
    drag(b,a+across*.4,a+across);
    CHECK(f.paper==1&&f.stage==Stage::Heating);
    drag(b,cell(f,1,1),cell(f,1,17));
    CHECK(quint8(f.heat.at(18*9+1))>=220&&f.heat.at(18*9+17)==0&&f.stage==Stage::Heating);
    snapshot(b,"iron");
    auto heat=f.heat;
    b.bind(&f,area);
    CHECK(f.heat==heat);
    for(int x=0;x<18&&f.stage==Stage::Heating;++x)drag(b,cell(f,x,0),cell(f,x,18));
    CHECK(f.stage==Stage::Peeling);
    drag(b,a,a+across);
    CHECK(f.stage==Stage::Lifting&&f.peel==1);
    int lifts=0;
    b.lift=[&]{++lifts;};
    click(b,cell(f,2,2));CHECK(lifts==1);

    auto art=example(3,3);
    art.pattern.target[2]=0; // outside notch
    art.pattern.target[4]=0; // empty interior cell
    art.placed=art.pattern.target;
    art.placed[8]=2;
    auto rendered=renderBeads(art.pattern,art.placed,300,true);
    CHECK(rendered.size()==QSize(300,300));
    CHECK(rendered.pixelColor(150,150).alpha()==0);
    CHECK(rendered.pixelColor(250,50).alpha()==0);
    CHECK(rendered.pixelColor(50,50).alpha()==255);
    CHECK(rendered.pixelColor(250,250).alpha()==255);
    CHECK(rendered.pixelColor(230,250).green()>85);
    CHECK(rendered.pixelColor(99,50).alpha()>200);
    CHECK(renderBeads(art.pattern,art.placed,300,false).pixelColor(150,150).alpha()>0);

    // Optional visual fixture for inspecting clear pen, tweezers and real target dots.
    auto sample=example(23,29);
    for(int y=0;y<29;y++)for(int x=0;x<23;x++){
        int i=y*23+x;
        int d=(x-11)*(x-11)+(y-14)*(y-14);
        sample.pattern.target[i]=d>106?0:d>74?1:y<11?2:y<14?3:4;
        if(x<12)sample.placed[i]=sample.pattern.target[i];
    }
    b.bind(&sample,area);
    sample.tool={8,3,0,2,6};
    b.refresh();mouse(b,QEvent::MouseMove,cell(sample,12,10),Qt::NoButton);
    snapshot(b,"pen");
    for(int x:{3,18})for(int y:{4,25}){
        mouse(b,QEvent::MouseMove,cell(sample,x,y),Qt::NoButton);
        snapshot(b,QString("pen-%1-%2").arg(x).arg(y));
    }
    mouse(b,QEvent::MouseMove,cell(sample,12,10),Qt::NoButton);
    sample.tool={1,1,0,2,1};
    b.refresh();snapshot(b,"tweezers");
    if(!qEnvironmentVariableIsEmpty("BEAD_TEST_IMAGE_DIR")){
        auto detail=example(21,18);
        for(int i=0;i<21*18;i++){
            int x=i%21;
            detail.pattern.target[i]=x<13?char(i%4+1):0;
            if(x<11)detail.placed[i]=detail.pattern.target[i];
        }
        detail.cell=64;
        detail.center={10,9};
        b.bind(&detail,area);
        snapshot(b,"detail");
        mouse(b,QEvent::MouseMove,cell(detail,11,8),Qt::NoButton);
        detail.tool={8,3,0,2,6};b.refresh();
        snapshot(b,"conflict");
        detail.tool={1,1,0,4,1};b.refresh();
        snapshot(b,"mismatch");
    }
    b.bind(nullptr,{});
    qInfo()<<"board interaction and rendering tests passed";
    return 0;
}
