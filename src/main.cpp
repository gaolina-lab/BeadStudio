#include "app.h"
#include "shell.h"

namespace {
class SessionFilter : public QObject {
public:
    bool eventFilter(QObject *obj,QEvent *e)override{
        if(e->type()==QEvent::Close&&(dynamic_cast<Board*>(obj)||dynamic_cast<Dock*>(obj))){
            e->ignore();
            if(auto d=dynamic_cast<Dock*>(obj))d->collapse(true);
            else for(auto w:QApplication::topLevelWidgets())if(auto d=dynamic_cast<Dock*>(w))d->collapse(true);
            return true;
        }
        return false;
    }
};
class HiddenWindows : public QObject {
    bool eventFilter(QObject *obj,QEvent *e)override{
        if(e->type()==QEvent::Polish)
            if(auto w=qobject_cast<QWidget*>(obj);w&&w->isWindow())
                w->setAttribute(Qt::WA_DontShowOnScreen);
        return false;
    }
};
}
int main(int argc,char** argv){
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("BeadStudio");
    QCoreApplication::setApplicationName("BeadStudio");
    QCoreApplication::setApplicationVersion("0.1.10");
    app.setApplicationDisplayName("赛博拼豆");
    app.setQuitOnLastWindowClosed(false);
    QImageReader::setAllocationLimit(128);
    app.setWindowIcon(QIcon(flowerIcon(64)));
#ifdef Q_OS_WIN
    if(app.platformName()=="offscreen"){
        for(const auto s:{"msyh.ttc","msyhbd.ttc"})
            QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR")+"/Fonts/"+s);
    }
    app.setFont(QFont("Microsoft YaHei UI",10));
#endif
    if(const int status=installationCommand();status>=0)return status;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    const auto args=app.arguments();
    if(args.value(1)=="--smoke-test"||args.value(1)=="--native-test"){
        if(app.platformName()!="offscreen"&&args.value(1)!="--native-test")return 7;
        if(app.platformName()=="offscreen")app.setAttribute(Qt::AA_DontUseNativeDialogs);
        HiddenWindows hide;
        if(args.value(1)=="--native-test"&&!qEnvironmentVariableIsSet("BEAD_TEST_VISIBLE"))
            app.installEventFilter(&hide);
        QTemporaryDir temp;if(!temp.isValid())return 6;
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,temp.path());
        Studio s;return s.smoke(temp.path());
    }
#ifdef Q_OS_WIN
    QString path=qEnvironmentVariable("LOCALAPPDATA");
    if(path.isEmpty())path=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
#else
    QString path=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
#endif
    path=QDir(path).filePath("BeadStudio");
    if(!QDir().mkpath(path)){ui::warn("无法建立作品库目录，请检查权限。");return 2;}
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,path+"/prefs");
    QLockFile single(path+"/instance.lock");single.setStaleLockTime(0);
    auto signal=path+"/activate";
    if(!single.tryLock(200)){
        if(single.error()!=QLockFile::LockFailedError){ui::warn("无法锁定作品库，请检查权限。");return 3;}
        QFile f(signal);if(!f.open(QIODevice::WriteOnly|QIODevice::Truncate))return 4;
        f.write(QByteArray::number(QDateTime::currentMSecsSinceEpoch()));return 0;
    }
    QFile f(signal);if(f.open(QIODevice::WriteOnly))f.close();
    Studio studio;
    if(!studio.open(path))return 5;
    SessionFilter filter;app.installEventFilter(&filter);
    QFileSystemWatcher watcher({signal});
    QTimer timer;timer.setSingleShot(true);timer.setInterval(100);
    QObject::connect(&watcher,&QFileSystemWatcher::fileChanged,&timer,[&]{timer.start();});
    QObject::connect(&timer,&QTimer::timeout,&studio,[&]{studio.wake();});
    return app.exec();
}
