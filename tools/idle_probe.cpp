#include "app.h"
#include <qt_windows.h>
#include <psapi.h>
#include <cstdio>

// A local process baseline. The offscreen Qt backend deliberately excludes DWM.
struct Sample {
    double coreSeconds=0,workingSet=0,privateBytes=0;
    Sample(){
        FILETIME start,end,kernel,user;
        GetProcessTimes(GetCurrentProcess(),&start,&end,&kernel,&user);
        auto ticks=[](FILETIME f){return double(f.dwHighDateTime)*4294967296.+double(f.dwLowDateTime);};
        coreSeconds=(ticks(kernel)+ticks(user))/10000000.;
        PROCESS_MEMORY_COUNTERS_EX pm{};pm.cb=sizeof(pm);
        GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm));
        workingSet=pm.WorkingSetSize/1048576.;
        privateBytes=pm.PrivateUsage/1048576.;
    }
};
class Draws:public QObject{
public:int count=0;
    bool eventFilter(QObject *obj,QEvent* e)override{
        if(e->type()==QEvent::Paint&&qobject_cast<QWidget*>(obj))count++;
        return false;
    }
};
int main(int argc,char** argv){
    qputenv("QT_QPA_PLATFORM","offscreen");
    QApplication app(argc,argv);app.setQuitOnLastWindowClosed(false);
    app.setOrganizationName("BeadProbe");app.setApplicationName("Probe");
    QTemporaryDir tmp;if(!tmp.isValid())return 1;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,tmp.path());
    auto mode=app.arguments().value(1);
    if(mode!="folded"&&mode!="ten"&&mode!="large")return 2;
    auto patterns=builtins();
    {
        Store store;if(!store.open(tmp.path()))return 3;
        if(mode=="ten")for(int i=0;i<10;i++){
            Entry art;art.work=newWork(patterns[i%patterns.size()]);auto &w=art.work;
            w.placed=w.pattern.target;w.stage=Stage::Finished;
            for(int j=0;j<w.placed.size();j++)if(w.placed.at(j))w.credited.setBit(j);
            art.art.visible=true;art.art.nx=.1+.2*(i%5);art.art.ny=i<5?.25:.75;
            if(!store.write(art,(i+1)*500))return 4;
        }
        Pattern p=patterns.first();
        if(mode=="large"){
            p.w=p.h=512;p.target.resize(512*512);
            for(int i=0;i<p.target.size();i++)p.target[i]=char(1+(i*7+i/512)%64);
        }
        Entry e;e.work=newWork(p);if(mode=="large")e.work.cell=24;
        if(!store.write(e,0))return 5;
    }
    Studio studio;if(!studio.open(tmp.path()))return 6;
    Draws draws;app.installEventFilter(&draws);
    QTimer::singleShot(500,&app,[&]{
        if(mode!="large")for(auto w:app.topLevelWidgets())if(auto d=dynamic_cast<Dock*>(w))d->collapse(true);
    });
    const bool sustained=app.arguments().contains("--long");
    const int warmup=sustained?60000:3000,seconds=sustained?600:61;
    Sample start;QElapsedTimer clock;
    QTimer sample;
    QList<double> memory;
    QObject::connect(&sample,&QTimer::timeout,&app,[&]{memory.append(Sample().workingSet);});
    QTimer::singleShot(warmup,Qt::PreciseTimer,&app,[&]{
        start=Sample();draws.count=0;clock.start();
        sample.setTimerType(Qt::PreciseTimer);sample.start(1000);
    });
    QTimer::singleShot(warmup+seconds*1000,Qt::PreciseTimer,&app,[&]{
        Sample end;double sec=clock.elapsed()/1000.;
        printf("%s  %.2fs  CPU %.3f%% of 1 core  working_set %.2f MiB  private %.2f MiB  paints %d\n",
          mode.toLatin1().constData(),sec,100.*(end.coreSeconds-start.coreSeconds)/sec,end.workingSet,end.privateBytes,draws.count);
        memory.append(end.workingSet);
        std::sort(memory.begin(),memory.end());
        printf("working_set_p95 %.2f MiB, samples %d\n",
               memory[(memory.size()*95-1)/100],int(memory.size()));
        app.exit(0);
    });
    return app.exec();
}
