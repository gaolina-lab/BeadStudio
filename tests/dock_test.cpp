#include "dock.h"
#include <QtTest/QtTest>

namespace {
Work colorful(){
    Work w;
    auto &p=w.pattern;
    p.w=p.h=8;
    p.palette.resize(65);
    for(int i=1;i<=64;++i){
        p.palette[i]=QColor::fromHsv((i*42+269)%360,90+(i*41)%120,195+(i*17)%60);
        p.target.append(char(i));
        w.placed.append(char(0));
    }
    return w;
}
QAbstractButton* button(Dock &dock,QString label){
    for(auto *b:dock.findChildren<QAbstractButton*>())
        if(b->isVisible()&&b->accessibleName().startsWith(label))return b;
    return nullptr;
}
void sendMouse(QWidget *child,QEvent::Type type,QPoint global){
    QMouseEvent e(type,child->mapFromGlobal(global),global,type==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                  type==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
    QCoreApplication::sendEvent(child,&e);
}
void scroll(QWidget *child){
    QPoint p=child->rect().center();
    QWheelEvent wheel(p,child->mapToGlobal(p),{},QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
    QCoreApplication::sendEvent(child,&wheel);
}
}

int main(int argc,char **argv){
    QApplication app(argc,argv);
#ifdef Q_OS_WIN
    if(app.platformName()=="offscreen"){
        for(auto s:{"msyh.ttc","msyhbd.ttc"})
            QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR")+"/Fonts/"+s);
    }
#endif
    QTemporaryDir state;
    if(!state.isValid())return 1;
    app.setOrganizationName("BeadDockTest");
    app.setApplicationName("Test");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,state.path());
#define CHECK(x) if(!(x)){qCritical()<<"failed:"<<#x<<"at"<<__LINE__;return __LINE__;}
    Work w=colorful();
    int changes=0;
    Dock dock;
    dock.loaded=[&]{++changes;dock.refresh();};
    dock.bind(&w);
    dock.show();
    QTest::qWait(50);
    const auto folder=qEnvironmentVariable("BEAD_TEST_IMAGE_DIR");
    auto capture=[&](QString name){
        return folder.isEmpty()||dock.grab().save(QDir(folder).filePath(name+".png"));
    };
    auto geometryFits=[&]{
        const auto screen=QGuiApplication::primaryScreen()->availableGeometry();
        if(!screen.contains(dock.geometry())||dock.geometry().intersects(dock.area()))return false;
        QList<QRect> bounds;
        for(auto b:dock.findChildren<QAbstractButton*>())if(b->isVisible()){
            if(!dock.rect().contains(b->geometry()))return false;
            for(const auto& other:bounds)if(other.intersects(b->geometry()))return false;
            bounds.append(b->geometry());
        }
        return !bounds.empty();
    };
    CHECK(geometryFits());
    auto *first=button(dock,"01"),*second=button(dock,"02");
    CHECK(first&&second);
    const auto screen=QGuiApplication::primaryScreen()->availableGeometry();
    auto visibleBins=[&]{
        int total=0;
        for(auto b:dock.findChildren<QAbstractButton*>())
            total+=b->isVisible()&&b->objectName()=="beadBin";
        return total;
    };
    // Desktop mode leaves a fixed 64 px toolbar with 4 px clearance on each
    // side. Colour count and display density must not enlarge the reserved area.
    CHECK(dock.width()==64&&screen.width()-dock.area().width()==72);
    CHECK(first->size()==QSize(64,49)&&second->y()-first->y()==49);
    CHECK(visibleBins()==qBound(1,(screen.height()-8-32-4*46)/49,64));
    CHECK(capture("dock-many"));
    auto pin=dock.findChild<QAbstractButton*>("pinWorkspace");
    CHECK(pin&&pin->isVisible()&&pin->isCheckable()&&!pin->isChecked());
    CHECK(button(dock,"固定到屏幕")==pin);
    int pinToggles=0;
    bool requested=false;
    dock.pinRequested=[&](bool on){requested=on;++pinToggles;};
    const auto frame=dock.geometry();
    QTest::mouseClick(pin,Qt::LeftButton);
    CHECK(requested&&pin->isChecked()&&button(dock,"取消置顶")==pin);
    CHECK(dock.geometry()==frame&&pinToggles==1&&changes==0&&capture("dock-pinned"));
    QTest::keyClick(pin,Qt::Key_Space);
    CHECK(!requested&&!pin->isChecked()&&pinToggles==2&&changes==0);
    dock.setPinned(true);
    CHECK(pin->isChecked()&&pinToggles==2);
    QTest::mousePress(first,Qt::LeftButton);
    CHECK(w.tool.held==1&&w.tool.color==1&&changes==1);
    QTest::qWait(150);
    CHECK(changes==1&&w.tool.held==1);
    QTest::mouseRelease(first,Qt::LeftButton);
    QTest::mouseClick(first,Qt::LeftButton);
    CHECK(changes==1&&w.tool.held==1);
    CHECK(second->toolTip().startsWith("02  ·")&&second->toolTip().contains("同色空位"));
    w.tool.cap=8;w.tool.tip=2;
    QTest::mousePress(second,Qt::LeftButton);
    CHECK(w.tool.held==8&&w.tool.color==2&&changes==2);
    // Moving out and back, waiting and releasing never schedule a refill.
    w.tool.held=3;
    sendMouse(second,QEvent::MouseMove,first->mapToGlobal(first->rect().center()));
    sendMouse(second,QEvent::MouseMove,second->mapToGlobal(second->rect().center()));
    QTest::qWait(150);
    QTest::mouseRelease(second,Qt::LeftButton);
    CHECK(w.tool.held==3&&changes==2);
    QTest::mouseClick(second,Qt::LeftButton);
    CHECK(w.tool.held==8&&w.tool.color==2&&changes==3);
    QTest::mouseClick(second,Qt::LeftButton);
    CHECK(w.tool.held==8&&changes==3);
    QTest::mouseClick(first,Qt::LeftButton);
    CHECK(w.tool.held==8&&w.tool.color==1&&changes==4);
    w.tool.held=4;
    QTest::keyClick(second,Qt::Key_Space);
    CHECK(w.tool.held==8&&w.tool.color==2&&changes==5);
    QTest::keyClick(second,Qt::Key_Return);
    CHECK(w.tool.held==8&&changes==5);
    w.tool.held=2;
    QTest::keyClick(second,Qt::Key_Enter);
    CHECK(w.tool.held==8&&changes==6);
    QTest::mouseClick(first,Qt::RightButton);
    CHECK(w.tool.held==0&&w.tool.color==2&&changes==7);
    for(int capacity:Caps){
        w.tool.cap=capacity;
        const int beforeLoad=changes;
        QTest::keyClick(second,Qt::Key_Return);
        CHECK(w.tool.held==capacity&&changes==beforeLoad+1);
        QTest::mouseClick(second,Qt::LeftButton);
        CHECK(w.tool.held==capacity&&changes==beforeLoad+1);
        QTest::mouseClick(second,Qt::RightButton);
        CHECK(w.tool.held==0&&changes==beforeLoad+2);
    }
    CHECK(w.count()==0);
    auto *gear=button(dock,"设置");
    CHECK(gear);
    auto before=gear->pos();
    if(!button(dock,"64")){
        scroll(second);
        CHECK(!button(dock,"01")&&button(dock,"02")&&gear->pos()==before);
    }
    auto *handle=button(dock,"收起");
    CHECK(handle);
    CHECK(handle->geometry()==QRect(0,0,64,32)&&button(dock,"新建")->y()==32);
    QTest::mouseClick(handle,Qt::LeftButton);
    CHECK(dock.collapsed()&&!gear->isVisible()&&!pin->isVisible());
    CHECK(geometryFits()&&capture("dock-folded"));
    QTest::mouseClick(handle,Qt::LeftButton);
    CHECK(!dock.collapsed()&&pin->isVisible()&&pin->isChecked());
    auto bounds=QGuiApplication::primaryScreen()->availableGeometry();
    auto top=QPoint(bounds.center().x(),bounds.top()+5);
    QTest::mousePress(handle,Qt::LeftButton);
    sendMouse(handle,QEvent::MouseMove,top);
    sendMouse(handle,QEvent::MouseButtonRelease,top);
    CHECK(dock.width()>dock.height()&&dock.y()==bounds.top()+4);
    CHECK(dock.height()==64&&bounds.height()-dock.area().height()==72);
    CHECK(handle->geometry()==QRect(0,0,32,64)&&second->size()==QSize(49,64));
    CHECK(visibleBins()==qBound(1,(bounds.width()-8-32-4*46)/49,64));
    CHECK(dock.area().top()>dock.geometry().bottom());
    CHECK(pin->isChecked()&&pin->isVisible()&&pinToggles==2);
    CHECK(geometryFits()&&capture("dock-horizontal"));
    Dock restored;
    CHECK(restored.y()==dock.y()&&restored.area()==dock.area());
    auto dockAt=[&](QPoint target){
        QTest::mousePress(handle,Qt::LeftButton);
        sendMouse(handle,QEvent::MouseMove,target);
        sendMouse(handle,QEvent::MouseButtonRelease,target);
    };
    dockAt({bounds.left()+4,bounds.center().y()});
    CHECK(dock.x()==bounds.left()+4&&dock.area().left()>dock.geometry().right());
    CHECK(geometryFits());
    dockAt({bounds.center().x(),bounds.bottom()-4});
    CHECK(dock.area().bottom()<dock.geometry().top()&&dock.geometry().bottom()==bounds.bottom()-4);
    CHECK(geometryFits());
    dockAt({bounds.right()-4,bounds.center().y()});
    CHECK(dock.area().right()<dock.geometry().left()&&dock.geometry().right()==bounds.right()-4);
    CHECK(pin->isChecked()&&pin->isVisible()&&pinToggles==2);
    dock.setPinned(false);
    CHECK(!pin->isChecked()&&pinToggles==2);
    CHECK(geometryFits());
    CHECK(w.tool.color==2&&w.tool.held==0);
    CHECK(!button(dock,"核对"));
    w.placed=w.pattern.target;
    dock.refresh();
    CHECK(button(dock,"核对"));
    CHECK(geometryFits());
    for(int i=1;i<5;i++){
        w.stage=Stage(i);
        dock.refresh();
        CHECK(gear->isVisible()&&!second->isVisible());
        CHECK(geometryFits());
    }
    dock.bind(nullptr);
    CHECK(gear->isVisible());
    dock.resetPosition();
    CHECK(dock.geometry().left()>dock.area().right());
    Work sample;
    sample.pattern.w=3;sample.pattern.h=2;
    sample.pattern.palette={Qt::transparent,QColor("#6e321e"),QColor("#fff0d9"),QColor("#ff748b"),
                            QColor("#f1343a"),QColor("#82d970"),QColor("#88c518")};
    for(int i=1;i<=6;++i)sample.pattern.target.append(char(i));
    sample.placed.fill(0,6);
    dock.bind(&sample);QApplication::processEvents();
    CHECK(geometryFits()&&capture("dock-collection"));
    const auto flower=flowerIcon(144);
    CHECK(!flower.isNull()&&flower.toImage().pixelColor(0,0).alpha()==0);
    CHECK(folder.isEmpty()||flower.save(QDir(folder).filePath("dock-flower.png")));
    auto* craft=button(dock,"工具");auto* album=button(dock,"相册");
    CHECK(craft&&album&&craft->x()==album->x()&&album->x()==gear->x());
    CHECK(craft->y()<album->y()&&album->y()<gear->y());
    CHECK(dock.width()==64&&screen.width()-dock.area().width()==72);
    if(bounds.height()>=518)CHECK(button(dock,"06"));
    sample.tool.color=3;dock.refresh();
    CHECK(geometryFits()&&capture("dock-selected"));
    qInfo()<<"Screen"<<bounds<<"dock"<<dock.geometry()<<"remaining"<<dock.area();
    qInfo()<<"Passed dock tests at DPR"<<dock.devicePixelRatioF();
    return 0;
}
