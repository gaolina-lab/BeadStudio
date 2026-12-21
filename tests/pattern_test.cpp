#include "pattern_processing.h"
#include <QtTest/QTest>
#include <numeric>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <psapi.h>
#endif

using namespace pattern_processing;

// These checks must remain active in packaged Release test builds.
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"%s:%d  %s\n",__FILE__,__LINE__,#x); \
    std::exit(1); } } while(false)

static void templates() {
    const auto museum=museumPatterns();
    CHECK(museum.size()==10);
    QSet<QString> unique;
    for(const auto& p:museum){
        CHECK(!unique.contains(p.name)&&!p.name.isEmpty());unique.insert(p.name);
        CHECK(p.palette.size()==65&&p.target.size()==p.w*p.h);
        for(auto id:p.target)CHECK(id>=1&&id<=64&&p.palette[id].alpha()==255);
    }
    auto sample=builtins();
    CHECK(sample.size()==10);
    CHECK(sample[0].name==QStringLiteral("暮海灯塔"));
    QSet<QString> names;
    for(const auto& p:sample) {
        CHECK(!p.name.trimmed().isEmpty() && !names.contains(p.name));
        names.insert(p.name);
        CHECK(p.w>=1 && p.w<=512 && p.h>=1 && p.h<=512);
        CHECK(p.target.size()==p.w*p.h);
        CHECK(p.palette.size()==65 && p.palette[0].alpha()==0);
        int total=0;
        QSet<QRgb> colors;
        for(char id:p.target) {
            CHECK(id>=0 && id<=64);
            if(id) {
                CHECK(p.palette[id].isValid() && p.palette[id].alpha()==255);
                colors.insert(p.palette[id].rgb());
                ++total;
            }
        }
        CHECK(total>0 && total<=p.target.size());
        CHECK(colors.size()>=2 && colors.size()<=64);
    }
    sample[0].target.fill(0);
    sample[0].palette[1]=Qt::transparent;
    CHECK(sample[0].target!=builtins()[0].target);
    CHECK(sample[0].palette!=builtins()[0].palette);
}

static void areaSampling() {
    auto palette=beadPalette();
    auto source=QImage(32,32,QImage::Format_RGBA8888);
    source.fill(QColor(0,255,0,0));
    for(int y=0;y<32;++y)
        for(int x=y%2;x<32;x+=2)
            source.setPixelColor(x,y,palette[29]);
    Settings opts;
    opts.longEdge=16;
    auto half=generate(source,opts);
    CHECK(half.total==256 && half.counts[29]==256);
    for(int y=1;y<32;y+=2)
        for(int x=1;x<32;x+=2)
            source.setPixelColor(x,y,Qt::transparent);
    CHECK(generate(source,opts).total==0);
    source.fill(Qt::transparent);
    opts.overrides=QByteArray(1024,char(2));
    CHECK(generate(source,opts).total==0);
    source.fill(QColor(40,30,90,127));
    CHECK(generate(source,opts).total==0);
    source.fill(QColor(40,30,90,128));
    CHECK(generate(source,opts).total==256);

    opts.removeBackground=false;
    opts.longEdge=512;
    source.fill(palette[46]);
    auto solid=generate(source,opts);
    CHECK(solid.pattern.w==512 && solid.pattern.h==512);
    CHECK(solid.total==262144 && solid.counts[46]==262144);
    opts.crop={4,7,24,18};
    auto portrait=generate(source,opts);
    CHECK(portrait.pattern.w==512 && portrait.pattern.h==384);
    opts.overrides.fill(char(1));
    CHECK(generate(source,opts).total==0);
    auto cancelled=std::make_shared<std::atomic_bool>(true);
    CHECK(generate(source,{},cancelled).pattern.target.isEmpty());
}

static QImage frame() {
    QImage source(64,64,QImage::Format_RGBA8888);
    source.fill(Qt::white);
    QPainter p(&source);
    p.fillRect(12,12,40,40,Qt::black);
    p.fillRect(14,14,36,36,Qt::white);
    p.fillRect(55,55,3,3,Qt::red);
    return source;
}

static void background() {
    auto source=frame();
    Settings opts;
    auto out=generate(source,opts);
    CHECK(out.total==1609 && out.counts[1]==36*36);
    CHECK(out.bounds==QRect(12,12,46,46));
    opts.overrides=QByteArray(64*64,0);
    opts.overrides[0]=char(2);
    opts.overrides[22*64+15]=char(1);
    auto manual=generate(source,opts);
    CHECK(manual.masked.pixelColor(0,0)==Qt::white);
    CHECK(manual.masked.pixelColor(15,22).alpha()==0);
    opts.overrides.clear();
    opts.maskCrop=source.rect();
    opts.crop=out.bounds;
    CHECK(generate(source,opts).masked==out.masked);

    QPainter p(&source);
    p.fillRect(0,0,12,12,Qt::red);
    p.fillRect(52,0,12,12,Qt::black);
    p.fillRect(0,52,12,12,Qt::blue);
    p.fillRect(52,52,12,12,Qt::green);
    p.end();
    auto fallback=generate(source,{});
    CHECK(fallback.total==4096 && !fallback.warning.isEmpty());
    CHECK(fallback.masked==source);
}

static void remapping() {
    const auto palette=beadPalette();
    QImage stripes(64,16,QImage::Format_RGBA8888);
    for(int y=0;y<16;++y)
        for(int x=0;x<64;++x)
            stripes.setPixelColor(x,y,palette[x+1]);
    Settings opts;
    opts.removeBackground=false;
    opts.maxColors=64;
    opts.adaptive=false; // bead64-v1 mapping and tie-breaks are unchanged.
    auto out=generate(stripes,opts);
    for(int i=1;i<=64;++i) CHECK(out.counts[i]==16);
    opts.maxColors=8;
    auto eight=generate(stripes,opts);
    CHECK(eight.total==1024);
    for(int i=1;i<=64;++i) CHECK((eight.counts[i]>0)==(i<=8));
    CHECK(std::accumulate(eight.counts.begin(),eight.counts.end(),0)==eight.total);
    opts.maxColors=64;
    CHECK(generate(stripes,opts).pattern.target==out.pattern.target);
}

// A deterministic test scene, not a re-quantised screenshot. These gradients
// exercise shadows, cool tinted greys and small warm details independently.
static QImage dusk() {
    QImage scene(334,512,QImage::Format_RGBA8888);
    QPainter p(&scene);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QLinearGradient sky(0,0,0,305);
    sky.setStops({{0,QColor("#15243f")},{.45,QColor("#50769b")},
                  {.78,QColor("#e8b496")},{1,QColor("#ffdc9e")}});
    p.fillRect(scene.rect(),sky);
    p.setBrush(QColor("#fff6d3"));
    p.drawEllipse(QPoint(215,164),32,32);
    QRandomGenerator rand(134236);
    for(int i=0;i<95;++i){
        auto x=rand.bounded(334),y=rand.bounded(110);
        p.drawEllipse(QPointF(x,y),.65,.65);
    }
    for(int j=0;j<3;++j){
        QPolygonF land;
        for(int x=0;x<=336;x+=3)
            land<<QPointF(x,214+j*30+18*std::sin(x*.051+j*4)+29*std::sin(x*.025+j*2)+rand.bounded(4));
        land<<QPointF(336,340)<<QPointF(0,340);
        p.setBrush(QColor::fromRgb(95-32*j,101-21*j,129-24*j));
        p.drawPolygon(land);
    }
    QLinearGradient lake(0,298,0,512);
    lake.setStops({{0,QColor("#8eb1bb")},{.3,QColor("#457f93")},{1,QColor("#141d3a")}});
    p.fillRect(0,298,334,220,lake);
    for(int i=0;i<160;++i){
        int y=rand.bounded(300,480);
        int x=rand.bounded(334);
        p.fillRect(x,y,rand.bounded(2,27),1,
                   x>180&&x<240 ? QColor(255,222,151,152) : QColor(116,190,214,89));
    }
    p.setBrush(QColor("#254749"));
    p.drawEllipse(QRect(-120,285,304,39));
    p.setBrush(QColor("#b65834"));
    p.drawRect(48,251,99,51);
    p.setBrush(QColor("#833c2c"));
    p.drawPolygon(QPolygon{{95,213},{148,255},{147,302},{91,302}});
    p.setBrush(QColor("#2b2939"));
    p.drawPolygon(QPolygon{{33,260},{77,218},{117,218},{70,260}});
    p.drawPolygon(QPolygon{{67,260},{115,214},{163,260},{153,260},{115,228},{78,260}});
    p.setBrush(QColor("#ffc75b"));
    p.drawRect(104,255,20,25);
    for(int x:{53,64})p.drawRect(x,266,7,12);
    p.setBrush(QColor("#483039"));p.drawRect(113,255,2,25);p.drawRect(104,266,20,2);
    p.drawRect(86,273,12,29);
    auto pine=[&](int cx,int h,int bottom,QColor shade){
        p.setBrush(shade);
        p.drawRect(cx-h/55,bottom-h,h/27,h);
        for(int k=0;k<9;++k) {
            int y=bottom-h+k*h/13;
            int half=h*(k+3)/72;
            p.drawPolygon(QPolygon{{cx,y},{cx-half,y+h/5},{cx,y+h/6},{cx+half,y+h/5}});
        }
    };
    pine(21,159,305,QColor("#1e3c43"));
    pine(41,119,306,QColor("#24424b"));
    pine(269,182,425,QColor("#162f40"));
    pine(313,321,449,QColor("#132633"));
    pine(296,227,447,QColor("#172236"));
    pine(22,109,453,QColor("#162438"));
    p.setBrush(QColor("#0e1827"));
    p.drawEllipse(QRect(-80,404,258,330));
    p.drawEllipse(QRect(105,425,393,220));
    p.setBrush(QColor("#172739"));
    p.drawEllipse(QRect(39,443,384,185));
    p.end();
    // Fixed fine grain near a dark boundary, without changing the silhouette.
    for(int y=0;y<scene.height();++y) {
        auto row=scene.scanLine(y);
        for(int x=0;x<scene.width();++x) {
            const int jitter=rand.bounded(-4,5);
            for(int channel=0;channel<3;++channel)
                row[x*4+channel]=uchar(std::clamp(int(row[x*4+channel])+jitter,0,255));
        }
    }
    return scene;
}

struct ErrorStats {
    double rmse,shadowRmse;
    int isolated;
};

static ErrorStats compareChart(const QImage& original,const Preview& out) {
    CHECK(original.size()==out.mosaic.size());
    CHECK(out.total==std::accumulate(out.counts.cbegin(),out.counts.cend(),0));
    CHECK(out.pattern.palette.size()==65 && out.pattern.palette.at(0).alpha()==0);
    const int w=original.width();
    int dark=0,dots=0;
    double squared=0,shadows=0;
    for(int y=0;y<original.height();++y) for(int x=0;x<w;++x) {
        const auto pixel=original.pixel(x,y),actual=out.mosaic.pixel(x,y);
        const int k=y*w+x;
        const int id=out.pattern.target.at(k);
        CHECK(id>=1 && id<=64 && out.pattern.palette.at(id).rgb()==actual);
        const int r=qRed(pixel)-qRed(actual),g=qGreen(pixel)-qGreen(actual),b=qBlue(pixel)-qBlue(actual);
        const double error=(r*r+g*g+b*b)/3.;
        squared+=error;
        if(qGray(pixel)<65){++dark;shadows+=error;}
        if(x>0 && x+1<w && y>0 && y+1<original.height()) {
            bool isolated=true;
            for(int delta:{-w-1,-w,-w+1,-1,1,w-1,w,w+1})
                if(out.pattern.target.at(k+delta)==id){isolated=false;break;}
            dots+=int(isolated);
        }
    }
    CHECK(dark>0 && out.total==original.width()*original.height());
    return {std::sqrt(squared/out.total),std::sqrt(shadows/dark),dots};
}

static void photoColors() {
    const auto photo=dusk();
    Settings opts;
    opts.removeBackground=false;
    opts.longEdge=512;opts.maxColors=16;
    opts.adaptive=false;
    const auto legacy=generate(photo,opts);
    CHECK(legacy.pattern.palette==beadPalette());
    opts.adaptive=true;
    const auto adaptive=generate(photo,opts);
    CHECK(adaptive.suggestedColors==64 && adaptive.suggestedLength==512);
    CHECK(adaptive.total==legacy.total);
    auto repeated=generate(photo,opts);
    CHECK(adaptive.pattern.target==repeated.pattern.target);
    CHECK(adaptive.pattern.palette==repeated.pattern.palette);
    auto automatic=opts;
    automatic.removeBackground=true;
    CHECK(generate(photo,automatic).pattern.target==adaptive.pattern.target);
    opts.maxColors=64;
    const auto detailed=generate(photo,opts);
    const auto baseline=compareChart(photo,legacy);
    const auto improved=compareChart(photo,adaptive);
    const auto fine=compareChart(photo,detailed);
    const auto path=qEnvironmentVariable("BEAD_IMPORT_SHOTS",qEnvironmentVariable("BEAD_TEST_IMAGE_DIR"));
    if(!path.isEmpty()){
        CHECK(QDir().mkpath(path));
        CHECK(photo.save(path+"/dusk-original.png"));
        CHECK(legacy.mosaic.save(path+"/dusk-fixed16.png"));
        CHECK(adaptive.mosaic.save(path+"/dusk-photo16.png"));
        CHECK(detailed.mosaic.save(path+"/dusk-photo64.png"));
        QImage sheet(1426,620,QImage::Format_RGB32);
        sheet.fill(QColor("#fff6e6"));
        QPainter p(&sheet);
        auto panel=[&](int i,QString title,const QImage& image,QString details){
            const int left=18+352*i;
            auto font=p.font();font.setPixelSize(20);font.setBold(true);p.setFont(font);
            p.setPen(QColor("#57321e"));
            p.drawText(QRect(left,10,334,39),Qt::AlignCenter,title);
            p.drawImage(left,55,image);
            font.setPixelSize(15);font.setBold(false);p.setFont(font);
            p.setPen(QColor("#734731"));p.drawText(QRect(left,572,334,37),Qt::AlignCenter,details);
        };
        panel(0,"原始测试图",photo,"山湖暮色 · 334 × 512 像素");
        panel(1,"固定色卡 · 16 色",legacy.mosaic,"0.1.2 配色方式");
        panel(2,"原图配色 · 16 色",adaptive.mosaic,"相同格数和颜色上限");
        panel(3,"原图配色 · 64 色",detailed.mosaic,"相同格数，增加色彩层次");
        p.end();
        CHECK(sheet.save(path+"/dusk-comparison.png"));
        QFile csv(path+"/color-quality.csv");
        CHECK(csv.open(QFile::WriteOnly|QFile::Text));
        QTextStream log(&csv);
        log<<"mode,rmse,shadow_rmse,isolated_8_neighbors\n";
        auto report=[&](QString mode,ErrorStats e){
            log<<mode<<','<<e.rmse<<','<<e.shadowRmse<<','<<e.isolated<<Qt::endl;
        };
        report("fixed16",baseline);report("photo16",improved);report("photo64",fine);
    }
    CHECK(improved.rmse<baseline.rmse*.75 && improved.shadowRmse<baseline.shadowRmse);
    CHECK(fine.rmse<improved.rmse && fine.shadowRmse<improved.shadowRmse);
    CHECK(improved.isolated<baseline.isolated);
    CHECK(adaptive.pattern.target.size()==legacy.pattern.target.size());
    CHECK(std::count_if(adaptive.counts.begin(),adaptive.counts.end(),[](int x){return x>0;})<=16);
    // The small bright lock on a dark gradient is rarer than every background
    // band. An occurrence-ranked palette would discard this focal colour.
    QImage marker(128,128,QImage::Format_RGBA8888);
    for(int y=0;y<128;++y)for(int x=0;x<128;++x)
        marker.setPixelColor(x,y,QColor(20+x,22+x,32+x));
    marker.setPixelColor(57,57,QColor("#ef5519"));
    opts.longEdge=128;opts.maxColors=8;
    const auto detail=generate(marker,opts);
    CHECK(detail.mosaic.pixelColor(57,57).red()>195 && detail.mosaic.pixelColor(57,57).blue()<75);
    CHECK(detail.mosaic.pixelColor(56,57).red()<125);
    // Flat artwork stays exact, including custom non-stock RGB values.
    marker.fill(QColor("#213445"));
    marker.setPixelColor(6,7,Qt::transparent);
    marker.setPixelColor(40,41,QColor("#c14740"));
    const auto exact=generate(marker,opts);
    CHECK(exact.mosaic.pixelColor(6,7).alpha()==0);
    CHECK(exact.mosaic.pixelColor(40,41)==QColor("#c14740") && exact.total==16383);
    CHECK(exact.mosaic.pixelColor(92,34)==QColor("#213445"));
    CHECK(!exact.suggestedLength);
}

static void illustrationModes() {
    // At 8 source pixels per cell, a two-pixel rule disappears into its
    // surroundings under plain area sampling. A separate transparent gutter
    // and an interior hole must remain untouched by colour cleanup.
    QImage lines(160,160,QImage::Format_RGBA8888);
    lines.fill(Qt::transparent);
    {
        QPainter p(&lines);
        p.fillRect(8,8,144,144,QColor("#ffe4b8"));
        p.fillRect(51,16,2,128,QColor("#241411"));
        p.fillRect(96,48,40,64,QColor("#cd4926"));
        p.fillRect(104,56,24,48,QColor("#fff2da"));
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(80,80,8,8,Qt::transparent);
    }
    Settings options;
    options.longEdge=20;
    auto plain=generate(lines,options);
    CHECK(!plain.illustrationApplied);
    options.illustration=IllustrationMode::Auto;
    auto chosen=generate(lines,options);
    CHECK(chosen.illustrationRecommended && chosen.illustrationApplied);
    CHECK(chosen.total==plain.total && chosen.pattern.w==20 && chosen.pattern.h==20);
    CHECK(chosen.pattern.palette.size()==65 && chosen.pattern.palette.first().alpha()==0);
    CHECK(std::accumulate(chosen.counts.cbegin(),chosen.counts.cend(),0)==chosen.total);
    CHECK(std::count_if(chosen.counts.cbegin(),chosen.counts.cend(),[](int n){return n>0;})<=16);
    CHECK(qGray(chosen.mosaic.pixel(6,7))+40<qGray(plain.mosaic.pixel(6,7)));
    for(int i=0;i<plain.pattern.target.size();++i)
        CHECK(bool(plain.pattern.target.at(i))==bool(chosen.pattern.target.at(i)));
    CHECK(chosen.mosaic.pixelColor(10,10).alpha()==0);
    CHECK(chosen.mosaic.pixelColor(9,10)==QColor("#ffe4b8"));
    // A remote swatch must not be borrowed for an antialiased edge between
    // two other paints. Preserve real one-cell accents of a known pigment.
    QImage blocks(200,200,QImage::Format_RGBA8888);
    const QColor paper("#ffffff"),berry("#d62d56"),pink("#ffacc5");
    blocks.fill(paper);
    {
        QPainter q(&blocks);
        q.fillRect(0,0,95,200,berry);
        q.fillRect(140,0,60,200,pink);
        q.fillRect(40,100,10,10,paper);
    }
    auto blockOptions=options;
    blockOptions.removeBackground=false;
    auto solid=generate(blocks,blockOptions);
    CHECK(solid.illustrationApplied&&solid.total==400);
    CHECK(solid.mosaic.pixelColor(4,10)==paper);
    CHECK(solid.mosaic.pixelColor(17,5)==pink);
    for(int y=0;y<20;++y){
        const QColor boundary=solid.mosaic.pixelColor(9,y);
        CHECK(boundary==paper||boundary==berry);
    }
    options.illustration=IllustrationMode::On;
    auto manual=generate(lines,options);
    CHECK(chosen.pattern.palette==manual.pattern.palette && chosen.pattern.target==manual.pattern.target);
    options.adaptive=false;
    auto fixed=generate(lines,options);
    CHECK(!fixed.illustrationApplied && fixed.pattern.palette==beadPalette());
    options.illustration=IllustrationMode::Off;
    CHECK(generate(lines,options).pattern.target==fixed.pattern.target);
    options.adaptive=true;
    // A continuous-tone ramp should keep its photo mapping in automatic mode.
    QImage gradient(180,144,QImage::Format_RGBA8888);
    for(int y=0;y<gradient.height();++y)for(int x=0;x<gradient.width();++x)
        gradient.setPixelColor(x,y,QColor(x+20,y+30,220-x));
    auto baseline=generate(gradient,options);
    options.illustration=IllustrationMode::Auto;
    auto photo=generate(gradient,options);
    CHECK(!photo.illustrationApplied && !photo.illustrationRecommended);
    CHECK(photo.pattern.target==baseline.pattern.target && photo.pattern.palette==baseline.pattern.palette);
    options.illustration=IllustrationMode::On;
    CHECK(generate(gradient,options).illustrationApplied);
    auto cancelled=std::make_shared<std::atomic_bool>(true);
    CHECK(generate(gradient,options,cancelled).pattern.target.isEmpty());
    // A flat matte along three edges may surround a cropped drawing. A
    // manual restoration has priority over the connected-background mask.
    QImage cut(160,400,QImage::Format_RGBA8888);cut.fill(Qt::white);
    {
        QPainter painter(&cut);
        painter.fillRect(64,32,96,336,QColor("#613e24"));
        painter.fillRect(68,36,92,328,QColor("#d89649"));
        painter.fillRect(126,105,20,26,QColor("#e65d65"));
        painter.fillRect(68,311,92,8,QColor("#fff5de"));
    }
    options.longEdge=48;options.maxColors=8;
    options.illustration=IllustrationMode::Auto;
    auto clipped=generate(cut,options);
    CHECK(clipped.illustrationApplied && clipped.masked.pixelColor(0,0).alpha()==0);
    CHECK(clipped.masked.pixelColor(159,180)==QColor("#d89649"));
    CHECK(clipped.total>0 && clipped.total<clipped.pattern.target.size()/2+48);
    CHECK(clipped.mosaic.pixelColor(16,14).green()<130);
    options.overrides=QByteArray(160*400,char(0));options.overrides[1]=2;
    CHECK(generate(cut,options).masked.pixelColor(1,0)==Qt::white);
    options.removeBackground=false;
    CHECK(generate(cut,options).total==clipped.pattern.target.size());
}

static void thinStrokeTopology() {
    // Two solid endpoints with a stroke just one quarter of a target cell
    // thick. Only the ink-bearing row may be restored.
    QImage source(256,128,QImage::Format_RGBA8888);
    source.fill(Qt::transparent);
    {
        QPainter painter(&source);
        painter.fillRect(32,32,48,64,Qt::black);
        painter.fillRect(176,32,48,64,Qt::black);
        painter.fillRect(80,62,96,2,Qt::black);
    }
    Settings settings;
    settings.longEdge=32;
    auto plain=generate(source,settings);
    CHECK(plain.total==96);
    settings.illustration=IllustrationMode::On;
    const auto repaired=generate(source,settings);
    CHECK(repaired.total==108 && repaired.masked==plain.masked);
    for(int y=0;y<16;++y)for(int x=0;x<32;++x){
        const int index=y*32+x;
        const bool connected=x>=10 && x<22 && y==7;
        CHECK(bool(repaired.pattern.target.at(index))==(connected||plain.pattern.target.at(index)));
        if(connected)CHECK(repaired.mosaic.pixelColor(x,y)==Qt::black);
    }
    // Test a one-pixel cut across the line, including a cut *inside* the
    // first endpoint, where the detached fragment shares an occupied cell.
    for(int x:{78,121}) {
        settings.overrides=QByteArray(source.width()*source.height(),char(0));
        for(int y=0;y<source.height();++y)settings.overrides[y*source.width()+x]=1;
        const auto split=generate(source,settings);
        CHECK(split.total==96 && split.masked.pixelColor(x,62).alpha()==0);
    }
    settings.overrides.clear();
    QImage gap=source;
    for(int y=0;y<gap.height();++y)gap.setPixelColor(91,y,Qt::transparent);
    CHECK(generate(gap,settings).total==96);
    // A connected silhouette already has its intended thickness. The
    // additional translucent edge has too little coverage to earn a bead.
    QImage band=source;
    {
        QPainter painter(&band);
        painter.fillRect(80,56,96,8,Qt::black);
        painter.fillRect(80,64,96,2,Qt::black);
    }
    CHECK(generate(band,settings).total==108);
    settings.crop=QRect(16,16,224,96);
    const auto cropped=generate(source,settings);
    CHECK(cropped.pattern.w==32 && cropped.pattern.h==14);
    for(int x=10;x<22;++x)CHECK(cropped.pattern.target.at(6*32+x));
}

static void fileFormats(const QString& path) {
    QString error;
    auto src=frame();
    src.setText("Location","Metadata must not be retained");
    CHECK(src.save(path,"PNG"));
    auto rgba=decode(path,error);
    CHECK(error.isEmpty() && rgba.size()==src.size());
    CHECK(rgba.format()==QImage::Format_RGBA8888 && rgba.textKeys().isEmpty());
    CHECK(rgba.colorSpace()==QColorSpace(QColorSpace::SRgb));
    CHECK(src.save(path,"BMP"));
    CHECK(decode(path,error).isNull() && !error.isEmpty());
    QFile f(path);
    CHECK(f.open(QIODevice::WriteOnly));
    f.write(QByteArray::fromHex("89504e470d0a1a0a000000086163544c"));
    f.close();
    CHECK(decode(path,error).isNull() && error.contains(QStringLiteral("动画")));
    CHECK(f.open(QIODevice::WriteOnly));
    CHECK(f.resize(32*1024*1024+1));
    f.close();
    CHECK(decode(path,error).isNull() && error.contains("32 MB"));
    for(auto size:{QSize(5000,4000),QSize(16385,1)}) {
        QImage large(size,QImage::Format_Mono);
        large.fill(1);
        CHECK(large.save(path,"PNG"));
        CHECK(decode(path,error).isNull() && error.contains(QString::number(size.width())));
    }
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    CHECK(buffer.open(QIODevice::WriteOnly));
    QImage phone(4032,3024,QImage::Format_RGB32);
    phone.fill(Qt::gray);
    CHECK(phone.save(&buffer,"JPEG"));
    buffer.close();
    phone={};
    // Synthetic EXIF orientation 6. Input dimensions are horizontal, output vertical.
    jpeg.insert(2,QByteArray::fromHex("ffe1002245786966000049492a0008000000010012010300010000000600000000000000"));
    CHECK(f.open(QIODevice::WriteOnly)); CHECK(f.write(jpeg)==jpeg.size());f.close();
    auto decoded=decode(path,error);
    CHECK(error.isEmpty() && decoded.size()==QSize(1536,2048));
    CHECK(f.remove());
    CHECK(decode(path,error).isNull() && !error.isEmpty());
    CHECK(!generate(decoded,{}).pattern.target.isEmpty());
}

// An opaque and a transparent region, soft edges, several palette colours and
// a deliberately non-square shape exercise the real photo workflow offline.
static QImage kitten() {
    QImage src(720,600,QImage::Format_RGBA8888);
    src.fill(Qt::transparent);
    QPainter p(&src);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ff942a"));
    p.drawPolygon(QPolygon{{96,291},{103,38},{306,145},{401,145},{615,38},{620,291}});
    p.setBrush(QColor("#fd887d"));
    p.drawPolygon(QPolygon{{145,220},{141,96},{298,183}});
    p.drawPolygon(QPolygon{{575,220},{579,96},{422,183}});
    p.setBrush(QColor("#25a294"));
    p.drawRoundedRect(207,413,306,97,48,48);
    p.setBrush(QColor("#ffcf24"));
    p.drawEllipse(QPoint(360,513),51,51);
    p.setBrush(QColor("#ffb634"));
    p.drawEllipse(QRect(68,110,584,360));
    p.setBrush(QColor("#e15c22"));
    for(int x:{300,360,420})p.drawRoundedRect(x-16,113,32,x==360?83:58,15,15);
    p.setBrush(QColor("#fff6df"));
    for(int x:{304,416})p.drawEllipse(QPoint(x,363),96,87);
    p.setBrush(QColor("#582820"));
    for(int x:{236,484})p.drawEllipse(QPoint(x,280),36,45);
    p.setBrush(Qt::white);
    for(int x:{224,472})p.drawEllipse(QPoint(x,265),12,12);
    p.setBrush(QColor("#e84662"));
    p.drawPolygon(QPolygon{{320,318},{400,318},{360,358}});
    p.setPen(QPen(QColor("#632f21"),12,Qt::SolidLine,Qt::RoundCap));
    for(int y:{341,381}) {
        p.drawLine(40,y,172,357);
        p.drawLine(548,357,680,y);
    }
    p.drawLine(345,528,375,528);
    p.drawArc(302,330,58,50,180*16,180*16);
    p.drawArc(360,330,58,50,180*16,180*16);
    return src;
}

static void memoryImages(const QString& path) {
    QString error;
    CHECK(normalizeImage({},error).isNull() && !error.isEmpty());
    for(const auto size:{QSize(16385,1),QSize(4000,4001)}) {
        QImage big(size,QImage::Format_Mono);
        CHECK(normalizeImage(big,error).isNull() && error.contains(QString::number(size.width())));
    }
    QImage edge(4000,4000,QImage::Format_Grayscale8);
    edge.fill(128);
    CHECK(normalizeImage(edge,error).size()==QSize(2048,2048));
    CHECK(error.isEmpty());
    QImage sample=kitten().scaled(2628,2190);
    sample.setText("Comment","Private clipboard metadata");
    CHECK(sample.save(path,"PNG"));
    auto fromFile=decode(path,error);
    CHECK(!fromFile.isNull() && error.isEmpty());
    sample.setDevicePixelRatio(2);
    auto pasted=normalizeImage(sample,error);
    CHECK(error.isEmpty() && pasted.devicePixelRatio()==1.);
    CHECK(pasted.textKeys().isEmpty() && pasted.width()==2048);
    CHECK(pasted.format()==QImage::Format_RGBA8888);
    CHECK(pasted.colorSpace()==QColorSpace(QColorSpace::SRgb));
    auto a=generate(fromFile,{}),b=generate(pasted,{});
    CHECK(a.total>0 && a.total==b.total && a.counts==b.counts);
    CHECK(a.pattern.target==b.pattern.target && a.pattern.palette==b.pattern.palette);
    auto cancelled=std::make_shared<std::atomic_bool>(true);
    CHECK(normalizeImage(sample,error,cancelled).isNull());
}

static void snapshot(QWidget* widget,const QString& name) {
    const auto dir=qEnvironmentVariable("BEAD_IMPORT_SHOTS",qEnvironmentVariable("BEAD_TEST_IMAGE_DIR"));
    if(dir.isEmpty())return;
    CHECK(QDir().mkpath(dir));
    QTest::qWait(40);
    CHECK(widget->grab().save(QDir(dir).filePath("import-"+name+".png")));
}

static void scrollChart(QWidget* canvas,int delta) {
    const auto pos=canvas->rect().center();
    QWheelEvent event(pos,canvas->mapToGlobal(pos),{},QPoint(0,delta),Qt::NoButton,
                      Qt::NoModifier,Qt::NoScrollPhase,false);
    QApplication::sendEvent(canvas,&event);
}

static void colorDialog(){
    const auto original=dusk();
    qApp->setProperty("beadReducedMotion",true);
    QTimer::singleShot(0,[]{
        auto dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dlg && dlg->objectName()=="importPreview");
        dlg->resize(916,630);
        auto button=[&](const QString& label)->QPushButton*{
            for(auto b:dlg->findChildren<QPushButton*>())if(b->text()==label)return b;
            qCritical()<<"Missing button"<<label;std::exit(1);
        };
        auto submit=dlg->findChild<QPushButton*>("importSubmit");
        auto hint=dlg->findChild<QPushButton*>("detailSuggestion");
        auto spin=dlg->findChild<QSpinBox*>();
        auto header=dlg->findChild<QLabel*>("presetValue");
        auto name=dlg->findChild<QLineEdit*>("patternName");
        CHECK(submit && hint && spin && header && name);
        auto wait=[&]{CHECK(QTest::qWaitFor([&]{return submit->isEnabled();},5000));};
        name->setText("山湖暮色");
        wait();
        CHECK(button("自动")->isChecked() && button("均衡")->isChecked());
        CHECK(dlg->findChild<QLabel*>("appliedStyle")->text().contains("原图配色"));
        button("更多调整")->click();spin->setValue(512);wait();
        CHECK(hint->isVisible() && hint->text().contains("64 色"));
        CHECK(spin->value()==512 && button("16 色")->isChecked());
        snapshot(dlg,"photo16");
        button("固定色卡")->click();CHECK(!submit->isEnabled());wait();
        CHECK(button("16 色")->isChecked() && spin->value()==512);
        snapshot(dlg,"fixed16");
        button("原图配色")->click();wait();hint->click();wait();
        CHECK(button("64 色")->isChecked() && spin->value()==512 && !hint->isVisible());
        CHECK(header->text().contains("自定义"));
        snapshot(dlg,"photo64");
        spin->setValue(173);
        button("固定色卡")->click();button("原图配色")->click();wait();
        CHECK(spin->value()==173 && button("64 色")->isChecked());
        button("精细")->click();wait();
        CHECK(spin->value()==128 && button("32 色")->isChecked());
        submit->click();
    });
    const auto selected=previewImage(nullptr,original);
    Settings opts;opts.longEdge=128;opts.maxColors=32;
    auto expected=generate(original,opts);
    CHECK(selected && selected->palette==expected.pattern.palette && selected->target==expected.pattern.target);
    qApp->setProperty("beadReducedMotion",false);
}

static void presetDialog(const QString& path) {
    auto sample=kitten();
    CHECK(sample.save(path,"PNG"));
    Settings autoStyle;autoStyle.illustration=IllustrationMode::Auto;
    auto original=generate(sample,autoStyle);
    qApp->setProperty("beadReducedMotion",true);
    QTimer::singleShot(0,[&] {
        auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dialog && dialog->objectName()=="importPreview");
        dialog->resize(916,630);
        auto button=[&](const QString& label) -> QPushButton* {
            for(auto b:dialog->findChildren<QPushButton*>()) if(b->text()==label) return b;
            qCritical()<<"Missing button"<<label;std::exit(1);
        };
        auto submit=dialog->findChild<QPushButton*>("importSubmit");
        auto spin=dialog->findChild<QSpinBox*>();
        auto label=dialog->findChild<QLabel*>("presetValue");
        auto canvas=dialog->findChild<QWidget*>("patternCanvas");
        auto summary=dialog->findChild<QLabel*>("importSummary");
        auto time=dialog->findChild<QLabel*>("importEstimate");
        auto name=dialog->findChild<QLineEdit*>("patternName");
        auto cutout=dialog->findChild<QCheckBox*>("removeBackground");
        CHECK(label && spin && submit && canvas && name && summary && time && cutout);
        auto wait=[&] { CHECK(QTest::qWaitFor([&]{return submit->isEnabled();},5000)); };
        CHECK(!spin->isVisible() && button("均衡")->isChecked());
        name->setText(QStringLiteral("橘子的小铃铛"));
        wait();
        CHECK(spin->value()==64 && button("16 色")->isChecked());
        CHECK(summary->text().contains(QString::number(original.total)+" 颗"));
        CHECK(time->text().contains("分钟") && time->toolTip().contains("每颗"));
        snapshot(dialog,"balanced");
        button("插画优化")->click();CHECK(!submit->isEnabled());wait();
        CHECK(!dialog->findChild<QLabel*>("appliedStyle")->text().size());
        button("自动")->click();wait();
        button("轻松拼")->click();
        CHECK(!submit->isEnabled() && spin->value()==32 && button("8 色")->isChecked());
        wait();
        CHECK(summary->text().contains("32 × 27"));
        button("精细")->click();
        CHECK(!submit->isEnabled() && spin->value()==128 && button("32 色")->isChecked());
        wait();
        CHECK(summary->text().contains("128 × 107"));
        button("更多调整")->click();
        CHECK(spin->isVisible());
        spin->setValue(14);
        CHECK(spin->value()==16 && label->text().contains("自定义"));
        button("64 色")->click();
        spin->setValue(600);
        CHECK(spin->value()==512 && !button("精细")->isChecked());
        CHECK(!submit->isEnabled());
        wait();
        CHECK(summary->text().contains("512 × 427"));
        snapshot(dialog,"advanced");
        for(int i=0;i<10;++i){
            button("轻松拼")->click();
            button("精细")->click();
        }
        button("均衡")->click();
        CHECK(!label->text().contains("自定义") && button("16 色")->isChecked());
        CHECK(!submit->isEnabled());
        wait();
        const auto total=summary->text();
        button("更多调整")->click();
        QTest::qWait(30);
        const auto unzoomed=canvas->grab().toImage();
        auto split=dialog->findChild<QCheckBox*>("splitPreview");
        CHECK(split&&split->isChecked());
        QTest::mousePress(canvas,Qt::LeftButton,{},canvas->rect().center());
        QTest::mouseMove(canvas,canvas->rect().center()+QPoint(110,0));
        QTest::mouseRelease(canvas,Qt::LeftButton,{},canvas->rect().center()+QPoint(110,0));
        CHECK(canvas->grab().toImage()!=unzoomed&&submit->isEnabled()&&summary->text()==total);
        split->click();CHECK(canvas->grab().toImage()!=unzoomed);
        snapshot(dialog,"assembled");
        split->click();CHECK(canvas->grab().toImage()==unzoomed);
        auto flat=dialog->findChild<QCheckBox*>("flatPreview");
        CHECK(flat&&!flat->isChecked());
        flat->click();
        CHECK(canvas->grab().toImage()!=unzoomed&&summary->text()==total&&submit->isEnabled());
        snapshot(dialog,"flat");
        flat->click();CHECK(canvas->grab().toImage()==unzoomed);
        scrollChart(canvas,960);
        CHECK(submit->isEnabled() && canvas->grab().toImage()!=unzoomed);
        const auto panStart=canvas->rect().center()+QPoint(64,0);
        auto beforePan=canvas->grab().toImage();
        QTest::mousePress(canvas,Qt::LeftButton,{},panStart);
        QTest::mouseMove(canvas,panStart+QPoint(34,-12));
        QTest::mouseRelease(canvas,Qt::LeftButton,{},panStart+QPoint(34,-12));
        CHECK(canvas->grab().toImage()!=beforePan);
        snapshot(dialog,"zoom");
        button("看全图")->click();
        CHECK(canvas->grab().toImage()==unzoomed && summary->text()==total && submit->isEnabled());
        auto compare=button("按住看原图");
        QTest::mousePress(compare,Qt::LeftButton);
        CHECK(canvas->grab().toImage()!=unzoomed);
        QTest::mouseRelease(compare,Qt::LeftButton);
        CHECK(canvas->grab().toImage()==unzoomed);
        button("裁剪")->click();
        scrollChart(canvas,240);CHECK(!submit->isEnabled());wait();
        snapshot(dialog,"crop");
        const auto cropped=summary->text();CHECK(cropped!=total);
        button("擦除")->click();
        dialog->findChild<QSlider*>()->setValue(130);
        QTest::mouseClick(canvas,Qt::LeftButton,{},canvas->rect().center());wait();
        auto erased=summary->text();CHECK(erased!=cropped);
        button("恢复")->click();
        QTest::mouseClick(canvas,Qt::LeftButton,{},canvas->rect().center());wait();
        CHECK(summary->text()==cropped);
        cutout->click();CHECK(!cutout->isChecked());
        button("轻松拼")->click();wait();
        button("均衡")->click();wait();
        CHECK(!cutout->isChecked());cutout->click();wait();
        CHECK(summary->text()==cropped);
        button("撤销一笔")->click();wait();CHECK(summary->text()==erased);
        button("撤销一笔")->click();wait();CHECK(summary->text()==cropped);
        button("完整范围")->click();wait();button("看图纸")->click();
        CHECK(summary->text()==total);
        dialog->resize(520,510);
        QTest::qWait(60);
        auto compact=dialog->findChild<QPushButton*>("compactOptions");
        auto parameters=dialog->findChild<QScrollArea*>("importOptions");
        CHECK(compact&&parameters&&compact->isVisible()&&canvas->isVisible()&&!parameters->isVisible());
        compact->click();QTest::qWait(20);
        CHECK(!canvas->isVisible()&&parameters->isVisible()&&parameters->height()>=180);
        compact->click();QTest::qWait(20);
        CHECK(canvas->isVisible()&&!parameters->isVisible()&&summary->text()==total);
        CHECK(dialog->rect().contains(QRect(submit->mapTo(dialog,QPoint()),submit->size())));
        snapshot(dialog,"compact");
        submit->click();
    });
    auto selected=previewImage(nullptr,sample);
    CHECK(selected && selected->name=="橘子的小铃铛" && selected->target==original.pattern.target);
    CHECK(selected->palette==original.pattern.palette);
    QTimer::singleShot(0,[]{
        auto dialog=QApplication::activeModalWidget();
        auto submit=dialog->findChild<QPushButton*>("importSubmit");
        CHECK(submit && QTest::qWaitFor([&]{return submit->isEnabled();},5000));
        submit->click();
    });
    const auto selectedFile=previewImage(nullptr,path);
    CHECK(selectedFile && selectedFile->target==selected->target && selectedFile->palette==selected->palette);
    CHECK(QFile::remove(path) && selected->target==original.pattern.target);
    qApp->setProperty("beadReducedMotion",false);
    for(const auto& invalid:{QImage(),QImage(16385,1,QImage::Format_Mono)}) {
        QTimer::singleShot(0,[]{
            auto dlg=QApplication::activeModalWidget();
            auto status=dlg->findChild<QLabel*>("importStatus");
            CHECK(status && QTest::qWaitFor([&]{return status->isVisible();},5000));
            CHECK(!status->text().isEmpty() && !dlg->findChild<QPushButton*>("importSubmit")->isEnabled());
            snapshot(dlg,"invalid");
            dlg->findChild<QPushButton*>("importCancel")->click();
        });
        CHECK(!previewImage(nullptr,invalid));
    }
}

static void dialogs(const QString& path) {
    CHECK(frame().save(path,"PNG"));
    int calls=0;
    QTimer::singleShot(0,[] {
        auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        CHECK(dialog);
        const auto buttons=dialog->findChildren<QPushButton*>();
        auto btn=[&](const QString& title) -> QPushButton* {
            for(auto b:buttons) if(b->text()==title) return b;
            return nullptr;
        };
        auto submit=btn(QStringLiteral("开始制作"));
        auto spin=dialog->findChild<QSpinBox*>();
        CHECK(submit && spin);
        auto wait=[&] {CHECK(QTest::qWaitFor([&]{return submit->isEnabled();},5000));};
        wait();
        QWidget* canvas=nullptr;
        for(auto w:dialog->findChildren<QWidget*>())
            if(w->accessibleName()==QStringLiteral("图纸与原图对照")) canvas=w;
        CHECK(canvas);
        btn(QStringLiteral("擦除"))->click();
        auto slider=dialog->findChild<QSlider*>();
        CHECK(slider);
        slider->setValue(240);
        QTest::mouseClick(canvas,Qt::LeftButton,{},canvas->rect().center());
        CHECK(!submit->isEnabled());
        CHECK(QTest::qWaitFor([&] {
            for(auto label:dialog->findChildren<QLabel*>())
                if(label->text().contains(QStringLiteral("这里还没有"))) return true;
            return false;
        },5000));
        CHECK(!submit->isEnabled());
        btn(QStringLiteral("撤销一笔"))->click();
        wait();
        btn(QStringLiteral("看图纸"))->click();
        for(int i=0;i<20;++i)
            spin->setValue(128+i);
        spin->setValue(128);
        btn(QStringLiteral("8 色"))->click();
        CHECK(!submit->isEnabled());
        wait();
        submit->click();
        CHECK(dialog->isVisible() && submit->isEnabled());
        submit->click();
        CHECK(!submit->isEnabled());
    });
    auto selection=previewImage(nullptr,path,[&](const Pattern& p) {
        CHECK(p.w==128 && p.h==128);
        CHECK(p.target.count(char(0))==4*(4096-1609));
        return ++calls==2;
    });
    CHECK(selection.has_value() && calls==2);
    for(int i=0;i<4;++i) {
        QTimer::singleShot(0,[] {
            auto dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            CHECK(dialog);dialog->reject();
        });
        CHECK(!previewImage(nullptr,path,{}));
    }
}

#ifdef Q_OS_WIN
// Optional standalone workload. Generate fixtures in a helper process so the
// import process's working-set peak does not include fixture generation.
static void makeFixtures(const QString& dir) {
    QImage image(4032,3024,QImage::Format_RGB32);
    QPainter p(&image);
    QLinearGradient bg(0,0,4032,3024);
    bg.setColorAt(0,QColor("#abdbf5"));bg.setColorAt(.55,QColor("#fff6ee"));
    bg.setColorAt(1,QColor("#bbdf95"));p.fillRect(image.rect(),bg);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRect(416,179,3200,2666),kitten());
    p.end();
    CHECK(image.save(dir+"/landscape.jpg","JPEG",94));
    CHECK(image.transformed(QTransform().rotate(90)).save(dir+"/portrait.jpg","JPEG",94));
}

static PROCESS_MEMORY_COUNTERS memoryCounters() {
    PROCESS_MEMORY_COUNTERS result{};
    CHECK(K32GetProcessMemoryInfo(GetCurrentProcess(),&result,sizeof(result)));
    return result;
}

static void importStress(const QString& dir,const QString& fixtures) {
    CHECK(QGuiApplication::platformName()=="offscreen");
    CHECK(QDir().mkpath(dir));
    CHECK(QProcess::execute(QCoreApplication::applicationFilePath(),{"--import-fixtures",fixtures})==0);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,fixtures);
    QCoreApplication::setOrganizationName("PatternImportTest");
    QCoreApplication::setApplicationName("ImportStress");
    QFile csv(QDir(dir).filePath("import-12mp.csv"));
    CHECK(csv.open(QFile::WriteOnly|QFile::Text));
    QTextStream out(&csv);
    out<<"round,first_ready_ms,working_set_bytes,process_peak_bytes,peak_minus_baseline_bytes\n";
    const auto base=memoryCounters().WorkingSetSize;
    qint64 fifth=0,twentieth=0;
    out<<"0,0,"<<base<<','<<memoryCounters().PeakWorkingSetSize<<",0\n";
    for(int i=1;i<=20;i++) {
        QElapsedTimer timer;timer.start();
        qint64 ready=0;
        QTimer::singleShot(0,[&]{
            auto dlg=QApplication::activeModalWidget();
            CHECK(dlg && dlg->objectName()=="importPreview");
            auto pick=[&](const QString& text)->QPushButton* {
                for(auto b:dlg->findChildren<QPushButton*>()) if(b->text()==text)return b;
                std::exit(1);
            };
            auto submit=pick("开始制作");
            auto summary=dlg->findChild<QLabel*>("importSummary");
            CHECK(QTest::qWaitFor([&]{return submit->isEnabled();},5000));
            ready=timer.elapsed();
            CHECK(summary->text().contains("64 × 48"));
            pick("轻松拼")->click();pick("精细")->click();
            CHECK(!submit->isEnabled());
            QTimer::singleShot(0,[&]{
                auto file=qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
                CHECK(file);
                file->selectFile(fixtures+"/portrait.jpg");
                CHECK(QMetaObject::invokeMethod(file,"accept",Qt::DirectConnection));
            });
            pick("换一张")->click();
            CHECK(QTest::qWaitFor([&]{return submit->isEnabled();},5000));
            CHECK(summary->text().contains("128 × 96")==false);
            CHECK(summary->text().contains("96 × 128"));
            pick("均衡")->click();pick("精细")->click();
            CHECK(!submit->isEnabled());
            pick("取消")->click();
        });
        CHECK(!previewImage(nullptr,fixtures+"/landscape.jpg"));
        QTest::qWait(400);
        const auto sample=memoryCounters();
        const auto stable=qint64(sample.WorkingSetSize);
        if(i==5)fifth=stable;
        if(i==20)twentieth=stable;
        out<<i<<','<<ready<<','<<stable<<','<<sample.PeakWorkingSetSize<<','
           <<sample.PeakWorkingSetSize-base<<Qt::endl;
    }
    const auto peak=memoryCounters().PeakWorkingSetSize-base;
    qInfo()<<"12 MP JPEG, 20 source replacements and cancellations, peak delta MiB"
           <<peak/1048576.<<"stable change (20 - 5) MiB"<<(twentieth-fifth)/1048576.;
    CHECK(peak<=192*1024*1024);
    CHECK(twentieth-fifth<=15*1024*1024);
}
#endif

int main(int argc,char** argv) {
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc,argv);
#ifdef Q_OS_WIN
    if(app.platformName()=="offscreen")
        for(const auto* font:{"msyh.ttc","msyhbd.ttc"})
            QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR")+"/Fonts/"+font);
    app.setFont(QFont("Microsoft YaHei UI",10));
#endif
    QImageReader::setAllocationLimit(128);
    QTemporaryDir temp;
    CHECK(temp.isValid());
#ifdef Q_OS_WIN
    if(const auto output=qEnvironmentVariable("BEAD_IMPORT_STRESS_DIR");!output.isEmpty()) {
        if(app.arguments().value(1)=="--import-fixtures")makeFixtures(app.arguments().at(2));
        else importStress(output,temp.path());
        return 0;
    }
#endif
    const auto path=temp.filePath(QStringLiteral("import.png"));
    templates();areaSampling();background();remapping();photoColors();illustrationModes();thinStrokeTopology();
    fileFormats(path);memoryImages(path);dialogs(path);presetDialog(path);colorDialog();
    return 0;
}
