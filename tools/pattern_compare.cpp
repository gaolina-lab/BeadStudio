// Offline visual audit. No application settings, user library or live clipboard.
// pattern_compare <source-directory> <output-directory>
// Optional provenance: ../test-sources.json next to the source directory.
#include "board.h"
#include "pattern_processing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace {
using namespace pattern_processing;
struct Mode { const char *id; int edge; int colors; IllustrationMode treatment; };
constexpr Mode modes[]={{"adaptive-64-16",64,16,IllustrationMode::Off},
                        {"auto-64-16",64,16,IllustrationMode::Auto},
                        {"illustration-64-16",64,16,IllustrationMode::On},
                        {"auto-128-32",128,32,IllustrationMode::Auto}};
constexpr int modeCount=int(std::size(modes));
using Results=std::array<Preview,modeCount>;

struct Input {
    QString file,title,author,license,hash,source,terms,attribution;
};
struct Stats {
    int used=0,isolated=0,thinInk=0;
    double rmse=0,ms=0;
};

void require(bool valid,const QString& message) {
    if(!valid)throw std::runtime_error(message.toStdString());
}

QList<Input> sources(const QDir& dir) {
    QList<Input> result;
    QFile metadata(dir.filePath("../test-sources.json"));
    if(metadata.exists()){
        require(metadata.open(QIODevice::ReadOnly),metadata.errorString());
        const auto document=QJsonDocument::fromJson(metadata.readAll());
        require(document.isArray(),"Expected a JSON array in "+metadata.fileName());
        for(auto value:document.array()){
            const auto entry=value.toObject();
            auto field=[&](const char *key){return entry.value(key).toString().trimmed();};
            Input item{field("file"),field("title"),field("author"),field("license"),
                       field("sha256"),field("source_url"),field("license_url"),field("attribution")};
            require(!item.file.isEmpty()&&item.file==QFileInfo(item.file).fileName()
                    && item.hash.size()==64,"Invalid file name or checksum in manifest: "+item.file);
            result.append(item);
        }
    }else{
        for(const auto& name:dir.entryList({"*.png","*.jpg","*.jpeg"},QDir::Files|QDir::NoSymLinks,QDir::Name))
            result.append(Input{name,QFileInfo(name).completeBaseName()});
    }
    require(!result.isEmpty(),"No PNG/JPEG inputs in "+dir.path());
    return result;
}

// Independent per-cell reference. Average the masked source over the exact
// cell footprint, weighted by coverage and alpha. This measures deviation
// from an area average, including intentional emphasis on line work. It
// cannot measure recognisability or how the plastic material looks.
Stats measure(const Preview& v) {
    const auto& image=v.masked;
    const auto& p=v.pattern;
    const int w=image.width(),h=image.height();
    require(v.total>0 && p.w>0 && p.h>0 && !image.isNull() && p.palette.size()==65
            && image.format()==QImage::Format_RGBA8888 && p.target.size()==p.w*p.h
            && v.mosaic.size()==QSize(p.w,p.h),"No usable grid");
    Stats stats;
    double sum=0;
    std::array<int,65> counts{};
    int occupied=0;
    for(int y=0;y<p.h;++y)for(int x=0;x<p.w;++x) {
        const int flat=y*p.w+x,id=uchar(p.target.at(flat));
        const int l=x*w,t=y*h,r=l+w,b=t+h;
        qint64 weight=0,channels[3]{};
        for(int j=t/p.h;j<=(b-1)/p.h;++j){
            const auto row=image.constScanLine(j);
            const auto dy=std::min(b,(j+1)*p.h)-std::max(t,j*p.h);
            for(int i=l/p.w;i<=(r-1)/p.w;++i){
                const auto dx=std::min(r,(i+1)*p.w)-std::max(l,i*p.w);
                const qint64 n=qint64(row[4*i+3])*dx*dy;
                weight+=n;
                for(int c=0;c<3;++c)channels[c]+=n*row[4*i+c];
            }
        }
        const auto actual=v.mosaic.pixel(x,y);
        const bool covered=weight*2>=qint64(w)*h*255;
        const bool additional=id&&!covered&&v.illustrationApplied&&weight>0;
        require(id<=64 && ((id>0)==covered||additional) &&
                actual==p.palette.at(id).rgba(),"Grid, alpha or colour lookup mismatch");
        stats.thinInk+=int(additional);
        if(!id)continue;
        ++counts[id];++occupied;
        const int stored[]={qRed(actual),qGreen(actual),qBlue(actual)};
        for(int c=0;c<3;++c) {
            const double error=double(channels[c])/weight-stored[c];
            sum+=error*error;
        }
        bool alone=true;
        for(int j=std::max(0,y-1);j<=std::min(p.h-1,y+1);++j)
            for(int i=std::max(0,x-1);i<=std::min(p.w-1,x+1);++i)
                if((i!=x || j!=y) && p.target.at(j*p.w+i)==id)alone=false;
        stats.isolated+=int(alone);
    }
    require(occupied==v.total && counts==v.counts,"Bead counts do not match target cells");
    stats.used=int(std::count_if(counts.begin(),counts.end(),[](int n){return n>0;}));
    stats.rmse=std::sqrt(sum/(3.*occupied));
    return stats;
}

void saveImage(const QDir& dir,const QString& file,const QImage& image,const QString& credit) {
    QImageWriter writer(dir.filePath(file),"PNG");
    writer.setText("Description",credit);
    require(writer.write(image),file+" "+writer.errorString());
}

QString quote(QString value) {
    value.replace('"',"\"\"");
    return '"'+value+'"';
}

// Compare the actual grids at integer magnification. Unmelted bead art comes
// directly from renderLooseBeads, never from an image of a different chart.
QImage sheet(const Input& item,const QSize& original,const QImage& source,
             const Results& v,const std::array<Stats,modeCount>& stats,const QImage& beads) {
    constexpr int col=384,margin=28,space=14;
    const int height=std::clamp(384*source.height()/source.width(),288,512);
    const int width=2*margin+(modeCount+2)*col+(modeCount+1)*space;
    QImage out(width,170+height,QImage::Format_RGB32);
    out.fill(Qt::white);
    QPainter p(&out);
    auto text=[&](QRect r,QString value,int px,bool bold,QColor ink,int align){
        auto font=p.font();font.setPixelSize(px);font.setBold(bold);
        p.setFont(font);p.setPen(ink);
        p.drawText(r,Qt::AlignVCenter|align,p.fontMetrics().elidedText(value,Qt::ElideRight,r.width()));
    };
    const QColor ink("#191923"),muted("#605d73");
    text({margin,8,width*2/3,40},item.title,24,true,ink,Qt::AlignLeft);
    text({width*2/3+margin,8,width/3-2*margin,40},
         QStringList{item.author,item.license}.join("   ").trimmed(),18,false,muted,Qt::AlignRight);
    auto method=[](const Preview& value){return value.illustrationApplied?"插画优化":"原图配色";};
    const QString titles[]={"原图","原图配色 · 64 格 / 16 色",
                            QString("自动选用%1 · 64 格 / 16 色").arg(method(v[1])),
                            "插画优化 · 64 格 / 16 色",
                            QString("自动选用%1 · 128 格 / 32 色").arg(method(v.back())),
                            "精细档 · 逐颗预览"};
    for(int i=0;i<modeCount+2;++i) {
        const int x=margin+i*(col+space);
        text({x,49,col,32},titles[i],18,true,i==2?QColor("#5939ba"):ink,Qt::AlignCenter);
        const QRect box(x,88,col,height);
        const bool grid=i>0 && i<=modeCount;
        const auto& art=i==0?source:(grid?v[i-1].mosaic:beads);
        QSize size=art.size().scaled(box.size(),Qt::KeepAspectRatio);
        if(grid)size=art.size()*std::min(col/art.width(),height/art.height());
        QRect dst({},size);dst.moveCenter(box.center());
        p.fillRect(box,QColor("#f5f4f8"));
        p.setRenderHint(QPainter::SmoothPixmapTransform,!grid);
        p.drawImage(dst,art);
        QString notes;
        if(!i)notes=QString("%1 × %2 px").arg(original.width()).arg(original.height());
        else if(grid){
            const auto& pat=v[i-1].pattern;
            notes=QString("%1 × %2 格    %3 色    %4 颗").arg(pat.w).arg(pat.h)
                        .arg(stats[i-1].used).arg(v[i-1].total);
        }else notes=QString("未熨烫    %1 颗").arg(v.back().total);
        text({x,94+height,col,32},notes,17,false,ink,Qt::AlignCenter);
    }
    text({margin,130+height,width-2*margin,29},
         QString("原图配色沿用 0.1.4 算法。格数指长边，色数为上限。均使用默认去背景设置。   %1").arg(item.source),
         15,false,muted,Qt::AlignLeft);
    return out;
}

// Exercise the real dialog offscreen, without saving anything to a user's
// library. Each independent submission must match its headless result.
void capturePreview(const QString& path,const QDir& dir,const QString& credit,
                    const Preview& expected,const Mode& mode) {
    int step=0;
    QTimer tick;
    QElapsedTimer elapsed;elapsed.start();
    QImage splitView,physical,flat,splitCanvas,physicalCanvas;
    const bool fine=mode.edge==128;
    QObject::connect(&tick,&QTimer::timeout,&tick,[&]{
        auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dlg)return;
        auto button=dlg->findChild<QPushButton*>("importSubmit");
        auto split=dlg->findChild<QCheckBox*>("splitPreview");
        auto solid=dlg->findChild<QCheckBox*>("flatPreview");
        auto canvas=dlg->findChild<QWidget*>("patternCanvas");
        auto applied=dlg->findChild<QLabel*>("appliedStyle");
        if(elapsed.elapsed()>12000 || !button || !split || !solid || !canvas || !applied){
            tick.stop();dlg->reject();return;
        }
        if(!button->isEnabled())return;
        if(step==0){
            if(!split->isChecked()||solid->isChecked()){dlg->reject();return;}
            const QString choice=fine?"精细":mode.treatment==IllustrationMode::Off?"原图配色":
                                 mode.treatment==IllustrationMode::On?"插画优化":"自动";
            for(auto b:dlg->findChildren<QPushButton*>()){
                if(b->text()!=choice)continue;
                if(choice=="自动"&&!b->isChecked()){dlg->reject();return;}
                dlg->resize(986,674);++step;
                if(!b->isChecked())b->click();
                return;
            }
            dlg->reject();return;
        }
        if(mode.treatment==IllustrationMode::Auto &&
           !applied->text().contains(expected.illustrationApplied?"插画优化":"原图配色")){
            dlg->reject();return;
        }
        if(!fine) {
            if(mode.treatment==IllustrationMode::Auto)splitView=dlg->grab().toImage();
            tick.stop();button->click();return;
        }
        if(step==1){
            splitView=dlg->grab().toImage();
            splitCanvas=canvas->grab().toImage();
            // Move the divider and verify that a real area of the canvas changed.
            auto mouse=[&](QEvent::Type kind,QPointF at){
                QMouseEvent event(kind,at,canvas->mapToGlobal(at),kind==QEvent::MouseMove?Qt::NoButton:Qt::LeftButton,
                                  kind==QEvent::MouseButtonRelease?Qt::NoButton:Qt::LeftButton,Qt::NoModifier);
                QCoreApplication::sendEvent(canvas,&event);
            };
            const auto middle=QPointF(canvas->rect().center());
            const auto moved=middle+QPointF(canvas->width()*.18,0.);
            mouse(QEvent::MouseButtonPress,middle);
            mouse(QEvent::MouseMove,moved);
            mouse(QEvent::MouseButtonRelease,moved);
            if(canvas->grab().toImage()==splitCanvas){dlg->reject();return;}
            split->click();++step;
        }else if(step==2){
            physicalCanvas=canvas->grab().toImage();
            if(split->isChecked()||physicalCanvas==splitCanvas){dlg->reject();return;}
            physical=dlg->grab().toImage();
            solid->click();++step;
        }else{
            if(!solid->isChecked()||canvas->grab().toImage()==physicalCanvas){dlg->reject();return;}
            flat=dlg->grab().toImage();tick.stop();button->click();
        }
    });
    tick.start(36);
    const auto actual=previewImage(nullptr,path);
    const auto& grid=expected.pattern;
    require(actual && actual->w==grid.w && actual->h==grid.h && actual->palette==grid.palette &&
            actual->target==grid.target,
            QString("Dialog/preview mismatch: %1 (%2, step %3)").arg(path,mode.id).arg(step));
    if(fine) {
        saveImage(dir,"window-split.png",splitView,credit);
        saveImage(dir,"window-beads.png",physical,credit);
        saveImage(dir,"window-flat.png",flat,credit);
    }else if(mode.treatment==IllustrationMode::Auto){
        saveImage(dir,"window-auto64.png",splitView,credit);
    }
}

QImage compare(const Input& item,const QDir& input,const QDir& output,QTextStream& csv) {
    const auto path=input.filePath(item.file);
    QFile original(path);
    require(original.open(QIODevice::ReadOnly),item.file+" cannot be opened");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    require(hash.addData(&original),item.file+" cannot be hashed");
    const auto digest=QString::fromLatin1(hash.result().toHex());
    require(item.hash.isEmpty() || digest==item.hash.toLower(),"Checksum mismatch: "+item.file);
    original.close();
    QString error;
    const auto source=decode(path,error);
    require(!source.isNull(),item.file+" "+error);
    auto raw=QImageReader(path).size();
    if(!raw.isValid())raw=source.size();
    const auto folder=QFileInfo(path).completeBaseName();
    require(!folder.isEmpty() && folder!="." && folder!="..","Unsafe file stem");
    const QDir dir(output.filePath(folder));
    require(output.mkpath(folder) && !QFileInfo(dir.path()).isSymLink(),"Invalid output: "+dir.path());
    const auto originalName=dir.filePath("original."+QFileInfo(item.file).suffix());
    if(QFile::exists(originalName)){
        QFile prior(originalName);hash.reset();
        require(prior.open(QIODevice::ReadOnly)&&hash.addData(&prior)
                &&hash.result().toHex()==digest.toLatin1(),"Different original already exists: "+originalName);
    }else require(QFile::copy(path,originalName),"Cannot copy "+item.file);
    const QString credit=QStringList{item.title,item.author,item.license,item.terms,item.source,
        item.attribution,"Derivatives: grid conversion, palette reduction and unmelted bead rendering in BeadStudio."}.join("\n");
    QSaveFile attr(dir.filePath("credits.txt"));
    const auto bytes=credit.toUtf8();
    require(attr.open(QFile::WriteOnly)&&attr.write(bytes)==bytes.size()&&attr.commit(),"Cannot write attribution");
    Results previews;
    std::array<Stats,modeCount> stats;
    for(int i=0;i<modeCount;++i) {
        const auto& mode=modes[i];
        Settings settings;
        settings.longEdge=mode.edge;settings.maxColors=mode.colors;settings.illustration=mode.treatment;
        auto& result=previews[i];
        QElapsedTimer timer;timer.start();
        result=generate(source,settings);
        const auto ms=timer.nsecsElapsed()/1e6;
        auto& s=stats[i];s=measure(result);s.ms=ms;
        const auto& p=result.pattern;
        require(s.used<=mode.colors&&std::max(p.w,p.h)==mode.edge,"Unexpected output settings: "+item.file);
        const bool expected=mode.treatment==IllustrationMode::On ||
                            (mode.treatment==IllustrationMode::Auto && result.illustrationRecommended);
        require(result.illustrationApplied==expected,"Style mismatch: "+item.file);
        if(i==2){
            const auto& autoPlan=previews[1];
            const auto& chosen=autoPlan.illustrationApplied?previews[2]:previews[0];
            require(autoPlan.pattern.target==chosen.pattern.target && autoPlan.pattern.palette==chosen.pattern.palette,
                    "Automatic style does not match its manual counterpart: "+item.file);
        }
        saveImage(dir,QString(mode.id)+".png",result.mosaic,credit);
        capturePreview(path,dir,credit,result,mode);
        csv<<quote(item.file)<<','<<digest<<','<<quote(item.author)<<','<<quote(item.license)<<','
           <<raw.width()<<','<<raw.height()<<','<<source.width()<<','<<source.height()<<','
           <<mode.id<<','<<mode.edge<<','<<mode.colors<<','<<p.w<<','<<p.h<<','
           <<result.total<<','<<s.used<<','<<QString::number(s.rmse,'f',4)<<','<<s.isolated<<','
           <<QString::number(s.ms,'f',3)<<','<<quote(result.warning)<<','<<quote(item.source)<<','
           <<int(result.illustrationRecommended)<<','<<int(result.illustrationApplied)<<','
           <<int(result.masked!=previews[0].masked)<<','<<s.thinInk<<Qt::endl;
    }
    const auto& fine=previews.back().pattern;
    const auto beads=renderLooseBeads(fine,{},128*16,false,true);
    require(beads.size()==QSize(16*fine.w,16*fine.h) && beads.hasAlphaChannel(),"Could not render beads");
    saveImage(dir,"beads-128-32.png",beads,credit);
    const auto row=sheet(item,raw,source,previews,stats,beads);
    saveImage(dir,"comparison.png",row,credit);
    return row;
}
}

int main(int argc,char** argv) {
    qputenv("QT_QPA_PLATFORM","offscreen");
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    app.setProperty("beadReducedMotion",true);
#ifdef Q_OS_WIN
    for(const auto* file:{"msyh.ttc","msyhbd.ttc"})
        QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR")+"/Fonts/"+file);
    app.setFont(QFont("Microsoft YaHei UI",10));
#endif
    QImageReader::setAllocationLimit(128);
    try {
        const auto args=app.arguments();
        require(args.size()==3,"Usage: pattern_compare <source-directory> <output-directory>");
        const QDir input(args[1]),output(args[2]);
        require(input.exists() && output.mkpath(".") && input.canonicalPath()!=output.canonicalPath(),
                "Supply separate input and output directories.");
        auto files=sources(input);
        QSaveFile table(output.filePath("comparison.csv"));
        require(table.open(QFile::WriteOnly),table.errorString());
        QTextStream csv(&table);
        csv.setGenerateByteOrderMark(true);
        csv<<"file,sha256,author,license,source_width,source_height,decoded_width,decoded_height,"
             "mode,long_edge,max_colors,width,height,beads,colors,cell_rgb_rmse,isolated_8,"
             "generate_ms,background_note,source_url,illustration_recommended,illustration_applied,mask_changed_vs_off,thin_ink_cells\n";
        QList<QImage> rows;
        int page=0;
        for(int i=0;i<files.size();++i){
            const auto& item=files[i];
            rows.append(compare(item,input,output,csv));
            if(rows.size()<3 && i+1<files.size())continue;
            int height=0;
            for(const auto& row:rows)height+=row.height();
            QImage board(rows.first().width(),height,QImage::Format_RGB32);
            QPainter painter(&board);int y=0;
            for(const auto& row:rows){
                painter.drawImage(0,y,row);y+=row.height();
                painter.fillRect(28,y-1,board.width()-56,1,QColor("#e3dfe9"));
            }
            painter.end();
            saveImage(output,QString("overview-%1.png").arg(++page,2,10,QChar('0')),board,
                      "See the source URLs and corresponding credits.txt files for attribution.");
            rows.clear();
        }
        csv.flush();
        require(csv.status()==QTextStream::Ok && table.commit(),"Cannot save summary CSV");
        QTextStream(stdout)<<"Compared "<<files.size()<<" input images, "<<files.size()*modeCount
                           <<" pattern variants and matching UI submissions."<<Qt::endl;
        return 0;
    }catch(const std::exception& e){
        QTextStream(stderr)<<QString::fromUtf8(e.what())<<Qt::endl;
        return 1;
    }
}
