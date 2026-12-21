#include "pattern_processing.h"
#include "board.h"
#include "pattern_illustration.h"
#include "board_art.h"
#include "studio_theme.h"

#include <QtEndian>
#include <QFutureWatcher>
#include <QPromise>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>

namespace pattern_processing {

QVector<QColor> beadPalette() {
    // bead64-v1. 0 is transparent, real colors start at 1.
    static constexpr QRgb colors[] = {
        0xffffff,0xf1ede5,0xd9d4cf,0xb6b6b9,0x87898f,0x555960,0x30313a,0x16151b,
        0xffecd3,0xffd5ae,0xe9b889,0xd09565,0xa76d4a,0x805037,0x583324,0x351e1c,
        0xffe4ec,0xffbacc,0xff8db1,0xef6699,0xe7477f,0xbc346b,0x912550,0x661d3f,
        0xffd4c8,0xffa18b,0xff705a,0xf05448,0xe13636,0xbf292c,0x922426,0x601d22,
        0xfff6bf,0xffe980,0xffd449,0xffb728,0xff9c48,0xf68129,0xe5671d,0xb74e1b,
        0xe0f5ae,0xb4e37d,0x8aca57,0x60af52,0x3b8c4e,0x29663c,0x205038,0x12392d,
        0xc3f7e6,0x83e0ce,0x41c4ba,0x228e96,0x91d5fa,0x539de2,0x3266b2,0x1d366f,
        0xece1ff,0xcfbbf7,0xab91e3,0x8863cb,0x6741a8,0x533280,0x3a2360,0x291746
    };
    static_assert(std::size(colors) == 64);
    QVector<QColor> palette;
    palette.reserve(65);
    palette.push_back(QColor(Qt::transparent));
    for (auto rgb : colors) palette.push_back(QColor::fromRgb(rgb));
    return palette;
}

// The collection is authored as indexed grids. New work stores its entire
// palette and target, so changing the starter set never changes saved pieces.
static Pattern artwork(const QString &name,int width,int height,
                       std::initializer_list<QRgb> swatches,const char *cells) {
    Pattern p{name,width,height,{},beadPalette()};
    Q_ASSERT(swatches.size()<=64);
    int slot=1;
    for(auto rgb:swatches)p.palette[slot++]=QColor::fromRgb(rgb);
    p.target.reserve(width*height);
    for(;*cells;++cells) {
        const int id=*cells=='.'?0:*cells-'A'+1;
        Q_ASSERT(id>=0 && id<slot);
        p.target.append(char(id));
    }
    Q_ASSERT(p.target.size()==width*height);
    return p;
}
} // namespace pattern_processing

QVector<Pattern> builtins() {
    using pattern_processing::artwork;
    static const QVector<Pattern> patterns{
#include "pattern_collection.inc"
    };
    return patterns;
}

QVector<Pattern> museumPatterns() {
    using pattern_processing::artwork;
    static const QVector<Pattern> patterns{
#include "museum.inc"
    };
    return patterns;
}

namespace pattern_processing {

static bool stopped(const CancelFlag& flag) {
    return flag && flag->load(std::memory_order_relaxed);
}

// Check the container itself, including APNG control chunks that still-image
// plugins can otherwise silently ignore. Restore the handle before decoding.
static QString validate(QFile& input, const CancelFlag& flag) {
    if (input.size() > 32 * 1024 * 1024)
        return QStringLiteral("图片超过 32 MB。请先缩小或压缩，再选择图片。");
    const auto signature = input.peek(8);
    const auto damaged = QStringLiteral("图片数据不完整。请重新导出为静态 PNG 或 JPEG。");
    const auto multi = QStringLiteral("当前仅支持单张图片。请将动画中的一帧另存为 PNG 或 JPEG。");
    if (signature == QByteArray::fromHex("89504e470d0a1a0a")) {
        if (!input.seek(8)) return damaged;
        for (int n=0; ; ++n) {
            if (n>100000 || stopped(flag)) return damaged;
            const auto header = input.read(8);
            if (header.size()!=8) return damaged;
            const qint64 len = qFromBigEndian<quint32>(header.constData());
            const auto name = header.mid(4);
            if (name=="acTL" || name=="fcTL" || name=="fdAT") return multi;
            if (len > input.size()-input.pos()-4 || !input.seek(input.pos()+len+4)) return damaged;
            if (name=="IEND") break;
        }
    } else if (signature.startsWith(QByteArray::fromHex("ffd8ff"))) {
        // Truncated JPEGs may decode as partially blank without an error.
        if (!input.seek(std::max<qint64>(0,input.size()-4096)) ||
            !input.read(4096).contains(QByteArray::fromHex("ffd9"))) return damaged;
    } else {
        return QStringLiteral("无法识别图片内容。请选择静态 PNG 或 JPEG，不能只修改扩展名。");
    }
    return input.seek(0) ? QString{} : damaged;
}

static bool validateSize(QSize size,QString& error) {
    if(size.isEmpty()) {
        error=QStringLiteral("没有可读取的图片，请重新选择或复制一张图片。");
        return false;
    }
    if(size.width()>16384 || size.height()>16384 || qint64(size.width())*size.height()>16000000) {
        error=QStringLiteral("原图为 %1 × %2 像素。请缩小到 1,600 万像素内，且最长边不超过 16,384 像素。")
                   .arg(size.width()).arg(size.height());
        return false;
    }
    return true;
}

static QSize workingSize(QSize s) {
    if(s.width()<=2048 && s.height()<=2048) return s;
    return s.scaled(2048,2048,Qt::KeepAspectRatio).expandedTo(QSize(1,1));
}

QImage decode(const QString& path, QString& error, const CancelFlag& flag) {
    error.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error=QStringLiteral("图片已经移走或没有读取权限。请重新选择本机的图片。");
        return {};
    }
    error=validate(file,flag);
    if (!error.isEmpty() || stopped(flag)) return {};
    QImageReader reader(&file);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    const auto fmt = reader.format().toLower();
    if ((fmt!="png" && fmt!="jpeg" && fmt!="jpg") || !reader.canRead()) {
        error=QStringLiteral("无法读取图片。请重新导出为标准 PNG 或 JPEG。");
        return {};
    }
    const QSize size=reader.size();
    if(!validateSize(size,error)) return {};
    if (reader.imageCount()>1) {
        error=QStringLiteral("请选择单帧 PNG 或 JPEG。");
        return {};
    }
    // Decode JPEG at working size. PNG uses the same resampling as pasted pixels.
    if (fmt!="png" && workingSize(size)!=size) reader.setScaledSize(workingSize(size));
    auto image=reader.read();
    if (stopped(flag)) return {};
    if (image.isNull()) {
        error=QStringLiteral("图片解码失败。请检查文件是否损坏，或另存为标准 PNG 或 JPEG。");
        return {};
    }
    return normalizeImage(std::move(image),error,flag);
}

QImage normalizeImage(QImage image, QString& error, const CancelFlag& flag) {
    error.clear();
    if(stopped(flag) || !validateSize(image.size(),error)) return {};
    if (image.size()!=workingSize(image.size()))
        image=image.scaled(workingSize(image.size()),Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
    if(stopped(flag)) return {};
    if (image.colorSpace().isValid() && image.colorSpace()!=QColorSpace(QColorSpace::SRgb))
        image=image.convertedToColorSpace(QColorSpace(QColorSpace::SRgb));
    image=std::move(image).convertToFormat(QImage::Format_RGBA8888);
    if (image.isNull()) {
        error=QStringLiteral("图片解码失败。请检查文件是否损坏，或另存为标准 PNG 或 JPEG。");
        return {};
    }
    // Recreate from pixels so EXIF text, DPI and devicePixelRatio never persist.
    QImage result(image.size(),QImage::Format_RGBA8888);
    if (result.isNull()) {
        error=QStringLiteral("图片过大，请缩小图片后重试。");
        return {};
    }
    for (int y=0;y<image.height();++y) {
        if (!(y%32) && stopped(flag)) return {};
        std::memcpy(result.scanLine(y),image.constScanLine(y),size_t(image.width())*4);
    }
    result.setColorSpace(QColorSpace(QColorSpace::SRgb));
    return result;
}

static QRgb cornerColor(const QImage& image,QRect rect) {
    std::array<std::array<uchar,144>,3> channels{};
    int n=0;
    for (int y=rect.top();y<=rect.bottom();++y) {
        auto px=image.constScanLine(y);
        for(int x=rect.left();x<=rect.right();++x,++n)
            for(int ch=0;ch<3;++ch) channels[ch][n]=px[4*x+ch];
    }
    for (auto& ch: channels) std::nth_element(ch.begin(),ch.begin()+n/2,ch.begin()+n);
    return qRgb(channels[0][n/2],channels[1][n/2],channels[2][n/2]);
}

static bool similar(int r,int g,int b,QRgb value) {
    return std::abs(r-qRed(value))<=24 && std::abs(g-qGreen(value))<=24 &&
           std::abs(b-qBlue(value))<=24;
}

struct Background {
    QByteArray remove;
    QString warning;
    bool croppedDrawing=false;
};

static Background floodMask(const QImage& source,const QRect& rect,bool allowOpenSide,const CancelFlag& flag) {
    const int width=source.width(), x0=rect.left(),y0=rect.top(),x1=rect.right(),y1=rect.bottom();
    for (int y=y0;y<=y1;++y) {
        if (!(y%32) && stopped(flag)) return {};
        const auto px=source.constScanLine(y);
        for (int x=x0;x<=x1;++x)
            if (px[4*x+3]<255) return {{},QStringLiteral("原图带透明区域，已保留原有轮廓。")};
    }
    const int w=std::min(12,std::max(1,rect.width()/6));
    const int h=std::min(12,std::max(1,rect.height()/6));
    const QRgb colors[]={cornerColor(source,{x0,y0,w,h}),cornerColor(source,{x1-w+1,y0,w,h}),
                          cornerColor(source,{x0,y1-h+1,w,h}),cornerColor(source,{x1-w+1,y1-h+1,w,h})};
    int best=0;
    QRgb seed=0;
    for (auto test:colors) {
        int n=0;
        for(auto ref:colors) if(similar(qRed(test),qGreen(test),qBlue(test),ref)) ++n;
        if (n>best) { best=n;seed=test; }
    }
    const Background fallback{{},QStringLiteral("未找到清晰的背景边界，已保留原图。可用擦除手动修整。")};
    if(best<3) return fallback;

    // A night scene can have four dark corners but completely different
    // material along its edges. Keep the frame unless most of the border
    // actually agrees with the presumed solid background.
    int matching=0,solid[4]{};
    auto checkEdge=[&](int side,int x,int y){
        const auto px=source.constScanLine(y)+4*x;
        matching+=int(similar(px[0],px[1],px[2],seed));
        if(std::max({std::abs(px[0]-qRed(seed)),std::abs(px[1]-qGreen(seed)),
                     std::abs(px[2]-qBlue(seed))})<=4)++solid[side];
    };
    for(int x=x0;x<=x1;++x){checkEdge(0,x,y0);checkEdge(1,x,y1);}
    for(int y=y0;y<=y1;++y){checkEdge(2,x0,y);checkEdge(3,x1,y);}
    const bool croppedDrawing=matching*5<8*(rect.width()+rect.height());
    if(croppedDrawing){
        // A cropped drawing can run off a single side of an otherwise
        // uniform matte. Demand a stronger match on the other three sides.
        int agreed=0;
        for(int side=0;side<4;++side)
            agreed+=solid[side]>=.97*(side<2?rect.width():rect.height());
        if(!allowOpenSide || agreed<3 || !illustration::inspect(source,rect,flag).recommended)
            return fallback;
    }

    QByteArray remove(width*source.height(),char(0));
    auto mask=remove.data();
    QVector<int> queue;
    queue.reserve(rect.width()*rect.height());
    auto visit=[&](int x,int y){
        const int index=y*width+x;
        if (mask[index]) return;
        const auto px=source.constScanLine(y)+x*4;
        if (!similar(px[0],px[1],px[2],seed)) return;
        mask[index]=1;
        queue.push_back(index);
    };
    for (int x=x0;x<=x1;++x) {visit(x,y0);visit(x,y1);}
    for (int y=y0;y<=y1;++y) {visit(x0,y);visit(x1,y);}
    for (int i=0;i<queue.size();++i) {
        if (!(i%4096) && stopped(flag)) return {};
        const int x=queue[i]%width,y=queue[i]/width;
        if(x>x0) visit(x-1,y);
        if(x<x1) visit(x+1,y);
        if(y>y0) visit(x,y-1);
        if(y<y1) visit(x,y+1);
    }
    const auto percent=queue.size()*100;
    const int area=rect.width()*rect.height();
    if (percent>area*99 || percent<area) return fallback;
    return {std::move(remove),{},croppedDrawing};
}

static int dist(int r,int g,int b, QRgb col) {
    const int dr=r-qRed(col),dg=g-qGreen(col),db=b-qBlue(col);
    return 3*dr*dr + 6*dg*dg + 2*db*db;
}

using Colors = std::array<QRgb,65>;
using Counts = std::array<int,65>;

struct Sample {
    int w=0,h=0;
    QVector<QRgb> rgb; // 0 for holes, opaque grid samples otherwise
};

static Sample sample(const QImage& img,QRect area,int length,
                     const CancelFlag& flag) {
    const int a=area.width(),b=area.height(),s=std::max(a,b);
    Sample out;
    const int w=out.w=std::max(1,(a*length+s/2)/s);
    const int h=out.h=std::max(1,(b*length+s/2)/s);
    out.rgb.resize(w*h);
    auto pix=out.rgb.data();
    // Work in integer subpixel units. Each target cell spans a*b units
    // even when the requested pattern is larger than the source image.
    for(int j=0;j<h;++j) {
        if(stopped(flag)) return {};
        const int sy=j*b,ey=sy+b;
        for(int i=0;i<w;++i) {
            const int sx=i*a,ex=sx+a;
            qint64 alpha=0,red=0,green=0,blue=0;
            for(int y=sy/h;y<=(ey-1)/h;++y) {
                const int dy=std::min(ey,(y+1)*h)-std::max(sy,y*h);
                const auto row=img.constScanLine(y+area.top())+4*area.left();
                for(int x=sx/w;x<=(ex-1)/w;++x) {
                    const int dx=std::min(ex,(x+1)*w)-std::max(sx,x*w);
                    const auto px=row+x*4;
                    const qint64 volume=dx*dy*px[3];
                    alpha+=volume;
                    red+=volume*px[0];
                    green+=volume*px[1];
                    blue+=volume*px[2];
                }
            }
            if (alpha*2<qint64(a)*b*255) continue;
            const int r=int((red+alpha/2)/alpha);
            const int g=int((green+alpha/2)/alpha);
            const int bl=int((blue+alpha/2)/alpha);
            pix[j*w+i]=qRgb(r,g,bl);
        }
    }
    return out;
}

// The original 64-colour mapping stays available for patterns using the
// published bead64-v1 indices, including its historical tie breaking.
static void fixedColors(const Sample& grid,int limit,Pattern& p,const CancelFlag& flag) {
    Colors colors{};
    Counts counts{};
    for(int i=1;i<=64;++i) colors[i]=p.palette[i].rgb();
    for(int i=0;i<grid.rgb.size();++i) {
        if(!(i%4096) && stopped(flag))return;
        const auto rgb=grid.rgb.at(i);
        if(!rgb)continue;
        int id=1,best=std::numeric_limits<int>::max();
        for(int k=1;k<=64;++k) {
            int d=dist(qRed(rgb),qGreen(rgb),qBlue(rgb),colors[k]);
            if(d<best){id=k;best=d;}
        }
        p.target[i]=char(id);
        ++counts[id];
    }
    std::array<int,64> ordered{};
    std::iota(ordered.begin(),ordered.end(),1);
    std::sort(ordered.begin(),ordered.end(),[&](int a,int b){
        return counts[a]==counts[b] ? a<b : counts[a]>counts[b];
    });
    std::array<uchar,65> remap{};
    for(int i=0;i<64;++i) {
        const auto id=ordered[i];
        if(i<limit) {remap[id]=uchar(id);continue;}
        const auto v=colors[id];
        int best=std::numeric_limits<int>::max();
        for(int j=0;j<limit;++j) {
            const int candidate=ordered[j];
            const int d=dist(qRed(v),qGreen(v),qBlue(v),colors[candidate]);
            if(d<best || (d==best && candidate<remap[id])) {
                best=d;remap[id]=uchar(candidate);
            }
        }
    }
    for(char& id:p.target)id=char(remap[uchar(id)]);
}

// Oklab keeps the spacing of shadows and hue differences meaningful. Work in
// this space until the final centres have been chosen, then store ordinary sRGB.
struct Lab {
    float l=0,a=0,b=0;
    Lab operator*(float w) const {return {l*w,a*w,b*w};}
    Lab& operator+=(Lab other){l+=other.l;a+=other.a;b+=other.b;return *this;}
};
static Lab perceptual(QRgb rgb) {
    static const auto linear=[]{
        std::array<float,256> table{};
        for(int i=0;i<256;++i) {
            const float v=i/255.f;
            table[i]=v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);
        }
        return table;
    }();
    const float r=linear[qRed(rgb)],g=linear[qGreen(rgb)],b=linear[qBlue(rgb)];
    const float l=std::cbrt(.41222147f*r+.53633254f*g+.05144599f*b);
    const float m=std::cbrt(.21190350f*r+.68069955f*g+.10739696f*b);
    const float s=std::cbrt(.08830246f*r+.28171884f*g+.62997870f*b);
    return {.21045426f*l+.79361779f*m-.00407205f*s,
            1.97799850f*l-2.42859221f*m+.45059371f*s,
            .02590404f*l+.78277177f*m-.80867577f*s};
}
static QRgb srgb(Lab c) {
    auto cube=[](float x){return x*x*x;};
    const float l=cube(c.l+.39633778f*c.a+.21580376f*c.b);
    const float m=cube(c.l-.10556135f*c.a-.06385417f*c.b);
    const float s=cube(c.l-.08948418f*c.a-1.29148555f*c.b);
    auto channel=[](float x){
        const float v=x<=.0031308f ? 12.92f*x : 1.055f*std::pow(x,1.f/2.4f)-.055f;
        return std::clamp(qRound(v*255.f),0,255);
    };
    return qRgb(channel(4.07674166f*l-3.30771159f*m+.23096993f*s),
                channel(-1.26843800f*l+2.60975740f*m-.34131940f*s),
                channel(-.00419609f*l-.70341861f*m+1.70761470f*s));
}
static float distance2(Lab x,Lab y,float chroma=1.8f) {
    const float dl=x.l-y.l,da=x.a-y.a,db=x.b-y.b;
    return dl*dl+chroma*(da*da+db*db);
}

// Suppress small local variations before assigning a discrete colour. Edges,
// holes and high-contrast single-pixel highlights cannot bleed into neighbours.
static void smoothTones(const Sample& grid,QVector<Lab>& samples,const CancelFlag& flag) {
    auto raw=samples;
    const int w=grid.w;
    for(int y=1;y+1<grid.h;++y){
        if(stopped(flag))return;
        for(int x=1;x+1<w;++x) {
            const int i=y*w+x;
            if(!grid.rgb.at(i))continue;
            const auto center=raw.at(i);
            Lab avg=center*2.f;
            float total=2;
            for(int d:{-w-1,-w,-w+1,-1,1,w-1,w,w+1}){
                if(!grid.rgb.at(i+d))continue;
                const auto neighbour=raw.at(i+d);
                const float t=1.f-distance2(center,neighbour)/.007225f;
                if(t<=0)continue;
                avg+=neighbour*(t*t);total+=t*t;
            }
            samples[i]=avg*(1.f/total);
        }
    }
}

using Palette=QVector<Lab>;
static int closest(Lab value,const Palette& centers,float chroma) {
    int best=0;
    auto d=distance2(value,centers[0],chroma);
    for(int k=1;k<centers.size();++k) {
        const float next=distance2(value,centers[k],chroma);
        if(next<d) {best=k;d=next;}
    }
    return best;
}

// Fit a deterministic palette on perceptual bins; every cell is mapped from
// its original, unbinned value afterwards. Small but distinctive accents get
// a chance to seed a centre even in a large neutral background.
static Palette fitColors(const Sample& grid,const Palette& pixels,int limit,float chroma,
                         const CancelFlag& flag) {
    struct Bin {
        Lab color;
        float count=0,importance=0,nearest=std::numeric_limits<float>::max();
        int cluster=-1;
    };
    QVector<Bin> bins;
    QVector<int> lookup(128*64*64,-1);
    int seed=0;
    for(int i=0;i<pixels.size();++i) {
        if(!grid.rgb.at(i))continue;
        auto c=pixels.at(i);
        auto axis=[](float v){return std::clamp(int(v*96+32),0,63);};
        const int key=(std::clamp(int(c.l*128),0,127)<<12)|(axis(c.a)<<6)|axis(c.b);
        int& idx=lookup[key];
        if(idx<0){idx=int(bins.size());bins.append(Bin{});}
        auto& bin=bins[idx];
        bin.color+=c;bin.count++;
        if(bin.count>bins[seed].count)seed=idx;
    }
    for(auto& bin:bins) {
        bin.color=bin.color*(1.f/bin.count);
        bin.importance=std::sqrt(bin.count);
    }
    Palette centers;
    while(centers.size()<limit && seed>=0 && !bins.isEmpty()) {
        if(stopped(flag))return {};
        auto point=bins[seed].color;
        centers.append(point);
        seed=-1;
        float maxScore=0;
        for(int i=0;i<bins.size();++i) {
            auto& bin=bins[i];
            bin.nearest=std::min(bin.nearest,distance2(point,bin.color,chroma));
            const float score=bin.nearest*bin.importance;
            if(score>maxScore){seed=i;maxScore=score;}
        }
    }
    for(int pass=0;pass<8;++pass){
        std::array<Lab,64> sums{};
        std::array<float,64> weights{};
        bool changed=false;
        for(int i=0;i<bins.size();++i){
            if(!(i%2048)&&stopped(flag))return {};
            auto& bin=bins[i];
            const int k=closest(bin.color,centers,chroma);
            changed|=k!=bin.cluster;bin.cluster=k;
            const float weight=bin.count+bin.importance;
            sums[k]+=bin.color*weight;weights[k]+=weight;
        }
        if(!changed)break;
        for(int k=0;k<centers.size();++k)
            if(weights[k]>0)centers[k]=sums[k]*(1.f/weights[k]);
    }
    return centers;
}

// A quantisation boundary can turn harmless grain into single stray beads.
// Vote from the unmodified assignment, accepting only near ties in quiet areas.
// Never change a hole, a true highlight or a line with two supporting cells.
static void cleanSpecks(Pattern& p,const Palette& pixels,const CancelFlag& flag) {
    std::array<Lab,65> colors{};
    for(int k=1;k<=64;++k)colors[k]=perceptual(p.palette[k].rgb());
    const auto before=p.target;
    const int w=p.w;
    for(int y=1;y<p.h-1;++y) {
        if(stopped(flag))return;
        for(int x=1;x<w-1;++x) {
            const int i=y*w+x;
            const int id=before.at(i);
            if(!id)continue;
            const int offsets[]={-w-1,-w,-w+1,-1,1,w-1,w,w+1};
            int vote=0,balance=0,support=0;
            for(int delta:offsets) {
                const int other=before.at(i+delta);
                if(other==id && ++support>=2)break;
                if(!balance)vote=other;
                balance+=other==vote?1:-1;
            }
            if(support>=2 || !vote || vote==id || balance<4)continue;
            if(std::count_if(std::begin(offsets),std::end(offsets),
                            [&](int d){return before.at(i+d)==vote;})<6)continue;
            if(distance2(colors[id],colors[vote])>.015625f)continue;
            if(distance2(pixels.at(i),colors[vote])<=distance2(pixels.at(i),colors[id])+.002f)
                p.target[i]=char(vote);
        }
    }
}

static void adaptiveColors(const Sample& grid,int limit,Pattern& p,const CancelFlag& flag,float chroma=1.8f) {
    Palette pixels(grid.rgb.size()),centers;
    QSet<QRgb> distinct;
    for(int i=0;i<grid.rgb.size();++i) {
        if(!(i%4096) && stopped(flag))return;
        const QRgb c=grid.rgb.at(i);
        if(!c)continue;
        pixels[i]=perceptual(c);
        // Do not smooth or reduce artwork which already fits the requested cap.
        if(distinct.size()<=limit && !distinct.contains(c)) {
            distinct.insert(c);centers.append(pixels.at(i));
        }
    }
    if(centers.isEmpty())return;
    const bool reduced=centers.size()>limit;
    if(reduced) {
        smoothTones(grid,pixels,flag);
        if(stopped(flag))return;
        centers=fitColors(grid,pixels,limit,chroma,flag);
    }
    if(centers.isEmpty() || stopped(flag))return;
    // Keep existing slot numbers where a material exactly matches the stock
    // palette. Every pattern, including a 64-colour photo, still has 65 slots.
    std::array<int,64> ids{};
    std::array<bool,65> used{};
    for(int k=0;k<centers.size();++k){
        const int slot=p.palette.indexOf(QColor::fromRgb(srgb(centers[k])));
        if(slot>0){ids[k]=slot;used[slot]=true;}
    }
    int next=1;
    for(int k=0;k<centers.size();++k){
        if(ids[k])continue;
        const auto c=QColor::fromRgb(srgb(centers[k]));
        int same=p.palette.indexOf(c);
        if(same>0 && used[same]){ids[k]=same;continue;}
        while(used[next])++next;
        p.palette[next]=c;ids[k]=next;used[next]=true;
    }
    for(int i=0;i<grid.rgb.size();++i){
        if(!(i%2048)&&stopped(flag))return;
        if(grid.rgb.at(i))p.target[i]=char(ids[closest(pixels.at(i),centers,chroma)]);
    }
    if(reduced) cleanSpecks(p,pixels,flag);
}

// This cache is local to one import worker. Recolouring never requantises
// a previously reduced grid and never needs to decode the source again.
struct Cache {
    qint64 key=0;
    QRect maskCrop;
    Background bg;
    QByteArray overrides;
    QImage masked;
    int length=0;
    QRect area;
    QRect bounds;
    Sample sampled;
    std::optional<illustration::Traits> style;
    Sample illustrated;
    bool openSide=false;
};

static Preview makePreview(const QImage& rgba,const Settings& settings,
                           Cache& cache,const CancelFlag& flag) {
    if(rgba.isNull() || stopped(flag)) return {};
    const auto rect=settings.crop.isEmpty()?rgba.rect():settings.crop.intersected(rgba.rect());
    if(rect.isEmpty()) return {};
    QRect maskCrop=settings.maskCrop.isEmpty()?rect:settings.maskCrop.intersected(rgba.rect());
    if(!settings.removeBackground) maskCrop=QRect{};

    const bool openSide=settings.adaptive && settings.illustration!=IllustrationMode::Off;
    if(cache.key!=rgba.cacheKey() || maskCrop!=cache.maskCrop || cache.openSide!=openSide) {
        cache={};
        cache.key=rgba.cacheKey();
        cache.maskCrop=maskCrop;
        cache.openSide=openSide;
        if(!maskCrop.isEmpty()) cache.bg=floodMask(rgba,maskCrop,openSide,flag);
        if(stopped(flag)) {cache={};return {};}
    }
    if(cache.overrides!=settings.overrides || cache.masked.isNull()) {
        cache.overrides=settings.overrides;
        cache.masked=rgba;
        cache.sampled={};
        cache.style.reset();
        cache.illustrated={};
        const bool manual=cache.overrides.size()==rgba.width()*rgba.height();
        const auto background=cache.bg.remove.constData();
        const auto overrideData=cache.overrides.constData();
        const auto automatic=!cache.bg.remove.isEmpty();
        if (automatic || manual) {
            for(int y=0;y<rgba.height();++y) {
                if (!(y%32) && stopped(flag)) {cache.masked={};return {};}
                auto px=cache.masked.scanLine(y);
                for(int x=0;x<rgba.width();++x) {
                    const int i=y*rgba.width()+x;
                    const int edit=manual?overrideData[i]:0;
                    if(edit==1 || (edit!=2 && automatic && background[i])) px[4*x+3]=0;
                }
            }
        }
    }
    Preview out;
    out.masked=cache.masked;
    out.warning=cache.bg.warning;
    const int length=std::clamp(settings.longEdge,16,512);
    if(cache.area!=rect || cache.length!=length || cache.sampled.rgb.isEmpty()) {
        int minX=rect.right()+1,minY=rect.bottom()+1,maxX=-1,maxY=-1;
        for(int y=rect.top();y<=rect.bottom();++y) {
            if (!(y%32) && stopped(flag)) return {};
            const auto row=out.masked.constScanLine(y);
            for(int x=rect.left();x<=rect.right();++x) {
                if(!row[4*x+3]) continue;
                minX=std::min(x,minX);minY=std::min(y,minY);
                maxX=std::max(x,maxX);maxY=std::max(y,maxY);
            }
        }
        cache.bounds={};
        if(maxX>=minX && maxY>=minY) cache.bounds={QPoint(minX,minY),QPoint(maxX,maxY)};
    }
    out.bounds=cache.bounds;
    Pattern& p=out.pattern;
    p.palette=beadPalette();
    if(cache.area!=rect || cache.length!=length || cache.sampled.rgb.isEmpty()) {
        if(cache.area!=rect)cache.style.reset();
        cache.area=rect;
        cache.length=length;
        cache.illustrated={};
        cache.sampled=sample(cache.masked,rect,length,flag);
        if(stopped(flag)) return {};
    }
    if(!cache.style){
        auto style=illustration::inspect(cache.masked,rect,flag);
        if(stopped(flag))return {};
        // A cropped drawing may lose its last visible transition when its
        // background is cleared. Keep Auto consistent with the mask it used.
        if(cache.bg.croppedDrawing)style.recommended=true;
        cache.style=style;
    }
    out.illustrationRecommended=cache.style->recommended;
    out.illustrationApplied=settings.adaptive && (settings.illustration==IllustrationMode::On ||
        (settings.illustration==IllustrationMode::Auto && out.illustrationRecommended));
    const auto& s=cache.sampled;
    p.w=s.w;p.h=s.h;
    const int limit=std::clamp(settings.maxColors,1,64);
    p.target=QByteArray(p.w*p.h,char(0));
    if(out.illustrationApplied){
        if(cache.illustrated.rgb.isEmpty()){
            auto enhanced=s;
            illustration::resample(cache.masked,rect,s.w,s.h,*cache.style,enhanced.rgb,flag);
            if(stopped(flag))return {};
            cache.illustrated=std::move(enhanced);
        }
        // Spend some of the palette on hue rather than near-identical greys.
        adaptiveColors(cache.illustrated,limit,p,flag,cache.style->flat?8.f:2.5f);
        if(stopped(flag))return {};
        if(rect.width()>s.w && rect.height()>s.h)
            illustration::consolidate(p,*cache.style,flag);
    }else if(settings.adaptive) adaptiveColors(s,limit,p,flag);
    else fixedColors(s,limit,p,flag);
    if(stopped(flag))return {};
    Colors colors{};
    for(int i=1;i<=64;++i)colors[i]=p.palette[i].rgb();
    out.mosaic=QImage(p.w,p.h,QImage::Format_ARGB32_Premultiplied);
    qint64 residual=0;
    for(int y=0;y<p.h;++y) {
        if(!(y%32) && stopped(flag)) return {};
        auto row=reinterpret_cast<QRgb*>(out.mosaic.scanLine(y));
        for(int x=0;x<p.w;++x) {
            const int i=y*p.w+x,id=uchar(p.target.at(i));
            row[x]=colors[id];
            if(!id) continue;
            ++out.counts[id];++out.total;
            const QRgb px=s.rgb.at(i);
            residual+=dist(qRed(px),qGreen(px),qBlue(px),colors[id]);
        }
    }
    // Recommend more detail only where the current palette loses real colour
    // variation. Never silently increase the number of beads or override a preset.
    if(out.total>=256 && residual>qint64(out.total)*11*6*6) {
        const int suggestedLength=length<128 && std::max(rect.width(),rect.height())>=128 ? 128 : length;
        const int suggestedColors=std::max(limit,suggestedLength>128 || limit>=32 ? 64 : 32);
        if(suggestedLength!=length || suggestedColors!=limit) {
            out.suggestedLength=suggestedLength;
            out.suggestedColors=suggestedColors;
        }
    }
    return out;
}

Preview generate(const QImage& source,const Settings& settings,const CancelFlag& flag) {
    Cache cache;
    return makePreview(source.convertToFormat(QImage::Format_RGBA8888),settings,cache,flag);
}
} // namespace pattern_processing

namespace {
using namespace pattern_processing;

enum class Mode { Beads, Crop, Erase, Restore };

QRectF fitted(const QSize& image, const QRectF& box) {
    QSizeF target = QSizeF(image).scaled(box.size(), Qt::KeepAspectRatio);
    return {box.center() - QPointF(target.width()/2, target.height()/2), target};
}

class PatternCanvas final : public QWidget {
public:
    QImage source;
    Preview preview;
    Settings settings;
    Mode mode = Mode::Beads;
    bool compare = false;
    bool flatPreview = false;
    bool divided = true;
    double divider=.50;
    int brush = 32;
    std::function<void()> started;
    std::function<void()> edited;

    PatternCanvas() {
        settings.illustration=IllustrationMode::Auto;
        setFocusPolicy(Qt::StrongFocus);
        setObjectName("patternCanvas");
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);
        setMinimumSize(160,68);
        setMouseTracking(true);
        setAccessibleName(QStringLiteral("图纸与原图对照"));
        reveal.setStartValue(0.0);
        reveal.setEndValue(1.0);
        reveal.setDuration(220);
        reveal.setEasingCurve(QEasingCurve::OutCubic);
        connect(&reveal,&QVariantAnimation::valueChanged,this,[this]{update();});
    }
    void showPreview(Preview result) {
        loose={};filtered={};
        previewCrop=settings.crop;
        const bool initialPreview=preview.mosaic.isNull();
        if(preview.pattern.palette!=result.pattern.palette) atlas.clear();
        preview=std::move(result);
        // Keep the same area under inspection when changing the bead count.
        if(!preview.mosaic.isNull()) {
            zoom=std::min(zoom,maximumZoom());
            if(initialPreview && preview.total && !qApp->property("beadReducedMotion").toBool())
                reveal.start();
        }
        update();
    }
    void fit() {
        zoom=1;
        focus={.5,.5};
        panning=sliding=false;
        if(mode==Mode::Beads) setCursor(Qt::ArrowCursor);
        update();
    }
    void setMode(Mode next) {
        reveal.stop();
        panning=sliding=false;
        mode=next;
        setCursor(mode==Mode::Beads ? (zoom>1 ? Qt::OpenHandCursor : Qt::ArrowCursor)
                                    : Qt::CrossCursor);
        update();
    }
    bool canUndo() const { return !undo.isEmpty(); }
    void undoStroke() {
        if(!canUndo()) return;
        const auto patch=undo.takeLast();
        used-=patch.before.sizeInBytes();
        QPainter p(&overlay);
        p.drawImage(patch.pos,patch.before);
        p.end();
        syncOverrides();
    }
    void resetEdits() {
        overlay={}; undo.clear(); used=0;
        settings.overrides.clear();
        edited();
    }
    void reset() {
        reveal.stop();
        fit();
        atlas.clear();
        source={}; preview={};previewCrop={};compare=false;loose={};filtered={};divider=.5;
        settings.crop={}; settings.maskCrop={};
        settings.overrides.clear();
        overlay={}; undo.clear(); used=0;
        dragging=false; stroke.clear();
        update();
    }

private:
    struct Patch { QPoint pos; QImage before; };
    QList<Patch> undo;
    qsizetype used=0;
    QImage overlay;
    BeadArt::Atlas atlas;
    QVariantAnimation reveal;
    QPointF focus{.5,.5}, panAnchor;
    double zoom=1;
    bool panning=false;
    bool sliding=false;
    QImage loose,filtered;
    QRect previewCrop;
    double dividerX()const{return 8.+divider*std::max(1,width()-16);}
    void moveDivider(double at){
        divider=std::clamp((at-8.)/std::max(1,width()-16),.025,.975);
        update();
    }
    bool dragging=false, moving=false;
    QRect initial;
    QPoint anchor,mouse;
    QPolygonF stroke;
    QRectF area() const {
        return fitted(source.size(),QRectF(rect()).adjusted(16,16,-16,-16));
    }
    double scale() const {return area().width()/source.width();}
    QPoint pixel(QPointF at) const {
        const auto px=(at-area().topLeft())/scale();
        return {std::clamp(qFloor(px.x()),0,source.width()-1),
                std::clamp(qFloor(px.y()),0,source.height()-1)};
    }
    QRectF cropBox() const {
        return {area().topLeft()+QPointF(settings.crop.topLeft())*scale(),
                QSizeF(settings.crop.size())*scale()};
    }
    void syncOverrides() {
        settings.overrides.resize(source.width()*source.height());
        auto bytes=settings.overrides.data();
        for(int y=0;y<source.height();++y)
            std::memcpy(bytes+y*source.width(),overlay.constScanLine(y),size_t(source.width()));
        edited();
    }
    void paintStroke(QPainter& p,QColor c) const {
        p.setPen(QPen(c,brush,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        if(stroke.size()==1) p.drawPoint(stroke.front());
        else p.drawPolyline(stroke);
    }
    void applyStroke() {
        if(stroke.isEmpty()) return;
        if(overlay.isNull()) {
            overlay=QImage(source.size(),QImage::Format_Grayscale8);
            overlay.fill(0);
        }
        const int pad=brush/2+2;
        const auto dirty=stroke.boundingRect().toAlignedRect()
                              .adjusted(-pad,-pad,pad,pad).intersected(source.rect());
        auto before=overlay.copy(dirty);
        used+=before.sizeInBytes();
        undo.push_back({dirty.topLeft(),before});
        while(used>8*1024*1024 || undo.size()>256) {
            used-=undo.first().before.sizeInBytes();
            undo.removeFirst();
        }
        QPainter p(&overlay);
        int value=mode==Mode::Erase ? 1 : 2;
        paintStroke(p,QColor(value,value,value));
        p.end();
        stroke.clear();
        syncOverrides();
    }

    // Viewing a chart must never edit the crop or request a new pattern.
    QRectF viewport() const {
        const auto pad=std::min(18,height()/15);
        return QRectF(rect()).adjusted(pad,pad,-pad,-pad);
    }
    double fittedCell() const {
        const auto view=viewport();
        return std::min(view.width()/preview.pattern.w,view.height()/preview.pattern.h);
    }
    double maximumZoom() const { return std::max(1.,64./fittedCell()); }
    QRectF chart() const {
        const auto view=viewport();
        const auto size=QSizeF(preview.mosaic.size())*(fittedCell()*zoom);
        auto axis=[](double start,double space,double extent,double center) {
            return start+(extent<=space ? (space-extent)*.5 :
                          std::clamp(space*.5-center*extent,space-extent,0.));
        };
        return {{axis(view.left(),view.width(),size.width(),focus.x()),
                 axis(view.top(),view.height(),size.height(),focus.y())},size};
    }
    QPointF pointOnChart(QPointF at) const {
        const auto board=chart();
        return {(at.x()-board.x())/board.width(),(at.y()-board.y())/board.height()};
    }
    void pinPoint(QPointF fraction,QPointF at) {
        const auto point=viewport().center()-at;
        const auto step=fittedCell()*zoom;
        focus=fraction+QPointF(point.x()/(preview.pattern.w*step),point.y()/(preview.pattern.h*step));
        focus=pointOnChart(viewport().center());
        update();
    }
    void drawOutput(QPainter& p,const QRectF& board,const QRectF& visible){
        const auto& pattern=preview.pattern;
        const auto step=board.width()/pattern.w;
        const auto side=std::max(pattern.w,pattern.h);
        const auto physical=step*devicePixelRatioF();
        if(flatPreview||physical<3){
            p.setRenderHint(QPainter::SmoothPixmapTransform,physical<1.);
            p.drawImage(board,preview.mosaic);return;
        }
        // Keep a reusable shaded assembly for the split view. Beyond
        // its useful magnification draw only visible cells from the material atlas.
        const auto resolution=std::clamp(side*16,768,2048);
        if(side<=150&&physical*side<=resolution*1.35){
            if(loose.isNull())loose=renderLooseBeads(pattern,{},resolution,false,true);
            if(!loose.isNull()){
                const auto wanted=(board.size()*devicePixelRatioF()).toSize().expandedTo({1,1});
                if(wanted.width()<loose.width()*.73){
                    if(filtered.size()!=wanted)
                        filtered=loose.scaled(wanted,Qt::IgnoreAspectRatio,Qt::SmoothTransformation);
                    p.drawImage(board,filtered);
                }else p.drawImage(board,loose);
                return;
            }
        }
        const int unit=std::clamp(qCeil(physical),4,128);
        const auto offset=visible.translated(-board.topLeft());
        const int x0=std::max(0,qFloor(offset.left()/step)-1),y0=std::max(0,qFloor(offset.top()/step)-1);
        const int x1=std::min(pattern.w,qCeil(offset.right()/step)+1),y1=std::min(pattern.h,qCeil(offset.bottom()/step)+1);
        const auto& shadow=BeadArt::castShadow(unit);
        // Draw the shadow layer before the bead walls, just as in the cached
        // version. Only the requested part of a magnified chart is allocated.
        QImage tile((visible.size()*devicePixelRatioF()).toSize().expandedTo({1,1}),QImage::Format_ARGB32_Premultiplied);
        if(tile.isNull())return;
        tile.setDevicePixelRatio(devicePixelRatioF());tile.fill(Qt::transparent);
        QPainter ink(&tile);ink.translate(-visible.topLeft());
        ink.setRenderHint(QPainter::Antialiasing);ink.setRenderHint(QPainter::SmoothPixmapTransform);
        ink.setBrush(Qt::black);ink.setPen(Qt::NoPen);
        for(int pass=0;pass<2;++pass){
            for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x) {
                const int i=y*pattern.w+x,id=pattern.target.at(i);
                if(!id)continue;
                const QRectF box(board.x()+x*step,board.y()+y*step,step,step);
                if(pass==0)ink.drawImage(box.adjusted(-step,-step,step,step),shadow);
                else ink.drawImage(box,atlas.image(unit,id,pattern.palette.at(id),true,false,0,0,false,false,i,true));
            }
        }
        ink.end();p.drawImage(visible.topLeft(),tile);
    }
    void drawPattern(QPainter& p) {
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if(preview.mosaic.isNull()||settings.crop!=previewCrop) {
            p.drawImage(fitted(settings.crop.size(),viewport()),source,settings.crop);return;
        }
        const auto board=chart();
        const auto visible=board.intersected(viewport());
        const double split=dividerX();
        p.save();
        p.setClipRect(visible,Qt::IntersectClip);
        if(compare||divided||reveal.state()==QAbstractAnimation::Running){
            p.drawImage(board,source,settings.crop);
        }
        if(compare){p.restore();return;}
        if(divided)p.setClipRect(QRectF(split,0,width()-split,height()),Qt::IntersectClip);
        if(reveal.state()==QAbstractAnimation::Running)p.setOpacity(reveal.currentValue().toReal());
        p.fillRect(visible,Qt::white);
        if(!divided||split<visible.right())drawOutput(p,board,visible);
        p.restore();
        if(!divided)return;
        // A small canvas needs its centre for the subject. The full divider
        // is draggable, even when the arrows sit just below the artwork.
        const auto radius=std::min(19.,height()*.063);
        const auto mid=height()<295?height()-radius-9:height()*.5;
        for(int i=6;i>0;--i){
            p.setPen(QPen(QColor(61,42,23,8),2+i*1.25));
            p.drawLine(QPointF(split,1),QPointF(split,height()-1));
        }
        p.setPen(QPen(Qt::white,2));p.drawLine(QPointF(split,1),QPointF(split,height()-1));
        p.setBrush(QColor(46,38,34,238));p.drawEllipse(QPointF(split,mid),radius,radius);
        p.setPen(QPen(Qt::white,1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        for(int sign:{-1,1}){
            const QPointF c(split+sign*radius*.49,mid);
            p.drawPolyline(QPolygonF{c+QPointF(-sign*radius*.23,-radius*.24),c,c+QPointF(-sign*radius*.23,radius*.24)});
        }
        if(height()<125||width()<224)return;
        QFont label=font();label.setPixelSize(12);label.setWeight(QFont::Medium);p.setFont(label);
        auto chip=[&](int x,const QString &s){
            const QRectF rect(x,height()-38,69,25);
            p.setPen(Qt::NoPen);p.setBrush(QColor(42,36,33,208));p.drawRoundedRect(rect,6,6);
            p.setPen(Qt::white);p.drawText(rect,Qt::AlignCenter,s);
        };
        if(split>110)chip(14,"原图");
        const bool blocks=flatPreview||devicePixelRatioF()*board.width()<3*preview.pattern.w;
        if(split<width()-110)chip(width()-83,blocks?"色块图纸":"拼豆成品");
    }
    void drawSource(QPainter& p) {
        const auto view=area();
        p.save();
        p.setClipRect(view);
        p.fillRect(view,QColor("#ffffff"));
        for(int y=0;y<view.height();y+=10)
            for(int x=(y/10)%2*10;x<view.width();x+=20)
                p.fillRect(QRectF(view.topLeft()+QPointF(x,y),QSizeF(10,10)),QColor("#efe9e0"));
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(view,compare || preview.masked.isNull() ? source : preview.masked);
        if(!compare) {
            p.save(); p.translate(view.topLeft()); p.scale(scale(),scale());
            if(!stroke.isEmpty())
                paintStroke(p,mode==Mode::Erase ? QColor(239,105,92,130) : QColor(46,177,129,150));
            p.restore();
            auto box=cropBox();
            QPainterPath veil; veil.addRect(view); veil.addRect(box);
            p.fillPath(veil,QColor(59,36,21,120));
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white,3)); p.drawRect(box);
            p.setPen(QPen(QColor("#377369"),1)); p.drawRect(box);
            if(mode==Mode::Crop) {
                p.setClipping(false);
                p.setBrush(Qt::white);
                for(auto pos:{box.topLeft(),box.topRight(),box.bottomLeft(),box.bottomRight()})
                    p.drawEllipse(pos,5,5);
            } else if(underMouse()) {
                const auto radius=brush*.5*scale();
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(Qt::black,2)); p.drawEllipse(QPointF(mouse),radius,radius);
                p.setPen(QPen(Qt::white,1)); p.drawEllipse(QPointF(mouse),radius,radius);
            }
        }
        p.restore();
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto inset=QRectF(rect()).adjusted(.5,.5,-.5,-.5);
        p.setPen(QPen(QColor("#e6ddcd"),1));p.setBrush(Qt::white);
        p.drawRoundedRect(inset,12,12);
        if(source.isNull()) {
            p.setPen(QColor("#60657a"));
            p.drawText(inset,Qt::AlignCenter,QStringLiteral("图片预览"));
            return;
        }
        if(mode==Mode::Beads) drawPattern(p);
        else drawSource(p);
    }
    bool event(QEvent *e)override{
        if(e->type()==QEvent::WindowDeactivate||e->type()==QEvent::UngrabMouse){
            sliding=panning=false;
            if(dragging){
                dragging=false;stroke.clear();
                if(mode==Mode::Crop)settings.crop=initial;
                if(edited)edited();
            }
            if(mode==Mode::Beads)unsetCursor();
        }
        return QWidget::event(e);
    }
    void mousePressEvent(QMouseEvent* e) override {
        if(source.isNull() || compare) return;
        if(mode==Mode::Beads) {
            if(divided&&e->button()==Qt::LeftButton&&
               (std::abs(e->position().x()-dividerX())<21||zoom<=1)){
                sliding=true;moveDivider(e->position().x());setCursor(Qt::SplitHCursor);return;
            }
            if(zoom>1 && (e->button()==Qt::LeftButton || e->button()==Qt::MiddleButton)) {
                panning=true;
                panAnchor=pointOnChart(e->position());
                setCursor(Qt::ClosedHandCursor);
            }
            return;
        }
        if(e->button()!=Qt::LeftButton || !area().adjusted(-5,-5,5,5).contains(e->position())) return;
        anchor=pixel(e->position());
        mouse=e->pos(); initial=settings.crop;
        moving=initial.contains(anchor);
        dragging=true;
        if(mode==Mode::Crop) {
            const auto box=cropBox();
            for(auto corner:{box.topLeft(),box.topRight(),box.bottomLeft(),box.bottomRight()}) {
                if(QLineF(e->position(),corner).length()<=12) {
                    moving=false;
                    anchor={corner.x()==box.left() ? initial.right() : initial.left(),
                            corner.y()==box.top() ? initial.bottom() : initial.top()};
                    break;
                }
            }
        } else {
            stroke={QPointF(anchor)+QPointF(.5,.5)};
        }
        started(); update();
    }
    void mouseMoveEvent(QMouseEvent* e) override {
        if(sliding){moveDivider(e->position().x());return;}
        if(panning) {pinPoint(panAnchor,e->position());return;}
        if(mode==Mode::Beads){
            auto next=divided&&std::abs(e->position().x()-dividerX())<21?Qt::SplitHCursor:
                      zoom>1?Qt::OpenHandCursor:Qt::ArrowCursor;
            if(cursor().shape()!=next)setCursor(next);
        }
        mouse=e->pos();
        if(dragging) {
            const auto pos=pixel(e->position());
            if(mode==Mode::Crop) {
                if(moving) {
                    auto top=initial.topLeft()+pos-anchor;
                    settings.crop.moveTo(std::clamp(top.x(),0,source.width()-initial.width()),
                                         std::clamp(top.y(),0,source.height()-initial.height()));
                } else {
                    settings.crop=QRect(QPoint(qMin(anchor.x(),pos.x()),qMin(anchor.y(),pos.y())),
                                        QPoint(qMax(anchor.x(),pos.x()),qMax(anchor.y(),pos.y())));
                }
            } else {
                auto point=QPointF(pos)+QPointF(.5,.5);
                if(stroke.last()!=point) stroke<<point;
            }
        }
        if(mode!=Mode::Beads) update();
    }
    void leaveEvent(QEvent*) override {update();}
    void mouseReleaseEvent(QMouseEvent* e) override {
        if(sliding){sliding=false;moveDivider(e->position().x());return;}
        if(panning) {
            panning=false;
            setCursor(Qt::OpenHandCursor);
            return;
        }
        if(!dragging || e->button()!=Qt::LeftButton) return;
        dragging=false;
        if(mode==Mode::Crop) {
            if(settings.crop!=initial) {settings.maskCrop={};fit();}
            edited();
        } else applyStroke();
        update();
    }
    void mouseDoubleClickEvent(QMouseEvent* e) override {
        if(mode==Mode::Beads){divider=.5;fit();}
        else QWidget::mouseDoubleClickEvent(e);
    }
    void keyPressEvent(QKeyEvent* e) override {
        if(divided&&mode==Mode::Beads&&(e->key()==Qt::Key_Left||e->key()==Qt::Key_Right)){
            moveDivider(dividerX()+(e->key()==Qt::Key_Right?1:-1)*width()*.04);return;
        }
        QWidget::keyPressEvent(e);
    }
    void wheelEvent(QWheelEvent* e) override {
        if(source.isNull() || dragging || panning || sliding || compare) return;
        if(mode==Mode::Beads && !preview.mosaic.isNull()) {
            const auto steps=e->pixelDelta().isNull()? e->angleDelta().y()/120.:e->pixelDelta().y()/60.;
            if(!steps)return;
            const auto anchorOnChart=pointOnChart(e->position());
            zoom=std::clamp(zoom*std::pow(1.2,steps),1.,maximumZoom());
            pinPoint(anchorOnChart,e->position());
            setCursor(zoom>1?Qt::OpenHandCursor:Qt::ArrowCursor);
            return;
        }
        if(mode!=Mode::Crop || !e->angleDelta().y()) return;
        const auto box=settings.crop;
        const auto pos=pixel(e->position());
        const double factor=std::min({std::pow(.86,e->angleDelta().y()/120.0),
             source.width()/double(box.width()),source.height()/double(box.height())});
        int w=qMax(1,qRound(box.width()*factor)),h=qMax(1,qRound(box.height()*factor));
        auto top=QPointF(pos)-(QPointF(pos-box.topLeft())*factor);
        settings.crop={std::clamp(qRound(top.x()),0,source.width()-w),
                       std::clamp(qRound(top.y()),0,source.height()-h),w,h};
        settings.maskCrop={};
        fit();
        edited();update();
    }
};

class BeadCounts final : public QWidget {
public:
    BeadCounts() {
        setMinimumWidth(208);
        setAccessibleName(QStringLiteral("各色用量"));
    }
    int populate(const Preview& preview) {
        colors.clear();
        for(int i=1;i<=64;++i)
            if(preview.counts[i]) colors.push_back({i,preview.pattern.palette[i],preview.counts[i]});
        setFixedHeight(qMax(1,int((colors.size()+1)/2))*lineStep);
        update();
        return int(colors.size());
    }
protected:
    void paintEvent(QPaintEvent*) override {
        if(!isEnabled()) return;
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        for(int i=0;i<colors.size();++i) {
            const auto& entry=colors.at(i);
            QPointF center(11+(i%2)*width()/2,lineStep/2+(i/2)*lineStep);
            p.save();
            p.translate(center);p.scale(.218,.218);BeadArt::bead(p,entry.color);
            p.restore();
            p.setPen(QColor("#393e52"));
            p.drawText(QRectF(center+QPointF(16,-lineStep/2),QSizeF(width()/2-28,lineStep)),
                       Qt::AlignVCenter|Qt::AlignLeft,QStringLiteral("%1 颗").arg(entry.count));
        }
    }
    bool event(QEvent* e) override {
        if(e->type()==QEvent::ToolTip && isEnabled()) {
            const auto ev=static_cast<QHelpEvent*>(e);
            const int i=(ev->y()/lineStep)*2+(ev->x()>=width()/2);
            if(i>=0 && i<colors.size()) {
                const auto& c=colors.at(i);
                QToolTip::showText(ev->globalPos(),QStringLiteral("%1 号    %2    %3 颗")
                    .arg(c.id).arg(c.color.name().toUpper()).arg(c.count),this);
                return true;
            }
        }
        return QWidget::event(e);
    }
private:
    static constexpr int lineStep=26;
    struct Entry {int id; QColor color; int count;};
    QVector<Entry> colors;
};

QString pickImage(QWidget* owner) {
    return QFileDialog::getOpenFileName(owner,QStringLiteral("从电脑导入"),{},
                QStringLiteral("静态图片 (*.png *.jpg *.jpeg *.PNG *.JPG *.JPEG)"));
}

struct Job {
    QImage source;
    QString error;
    Preview preview;
};

QThreadPool& imagePool() {
    // One decoder at a time, including when the previous dialog was closed.
    static QThreadPool* pool=[] {
        auto result=new QThreadPool(qApp);
        result->setMaxThreadCount(1);
        result->setExpiryTimeout(2500);
        return result;
    }();
    return *pool;
}

class ImportDialog final : public QDialog {
public:
    std::optional<Pattern> selection;
    ImportDialog(QWidget* parent, const QString& path, const QImage& memory,
                 std::function<bool(const Pattern&)> callback)
        : QDialog(parent), onConfirm(std::move(callback)) {
        setObjectName("importPreview");
        setWindowTitle(QStringLiteral("用自己的图片制作"));
        setWindowFlag(Qt::WindowContextHelpButtonHint,false);
        setStyleSheet(StudioTheme::sheet()+QStringLiteral(R"(
            QDialog#importPreview {background:qlineargradient(x1:0,y1:0,x2:.9,y2:1,stop:0 #fffcf4,stop:1 #f4ede1);}
            QLabel[section=true] {font-weight:600;color:#533f2c;}
            QLabel[muted=true] {color:#76664c; font-size:12px;}
            QLabel#importStatus {color:#70472e; font-size:13px;}
            QLabel#importSummary {font-size:15px;}
            QPushButton[segment=true] {min-height:20px; min-width:0; padding:5px 7px;}
            QPushButton[preset=true] {min-height:28px;}
            QPushButton#detailSuggestion {color:#335f56; background:#e4efe7; border-color:#c6ded0;}
            QPushButton#detailSuggestion:hover {background:#cfdfd3;}
            QScrollArea, QScrollArea > QWidget > QWidget {background:transparent; border:none;}
            QScrollArea#importOptions {background:#fffdf7; border:1px solid #e8dbc7; border-radius:12px;}
        )"));

        main=new QVBoxLayout(this);
        main->setContentsMargins(20,16,20,18); main->setSpacing(12);
        auto header=new QHBoxLayout;
        auto title=new QLabel(QStringLiteral("拼豆预览"));
        title->setProperty("heading",true);
        header->addWidget(title);
        local=muted(QStringLiteral("仅在本机处理图片"));
        local->setObjectName("badge");
        header->addWidget(local);
        header->addStretch();
        auto change=action(QStringLiteral("换一张"),[this] {
            auto file=pickImage(this);
            if(!file.isEmpty()) load(file);
        });
        header->addWidget(change);
        main->addLayout(header);

        body=new QBoxLayout(QBoxLayout::LeftToRight);
        body->setSpacing(20);
        scene=new QVBoxLayout;
        scene->setSpacing(9);
        toolbar=new QHBoxLayout;
        auto modes=new QButtonGroup(this);
        auto addMode=[&](QString text,Mode mode){
            auto btn=action(text,[this,mode] {switchMode(mode);});
            btn->setCheckable(true); modes->addButton(btn);
            toolbar->addWidget(btn);
            return btn;
        };
        viewBeads=addMode(QStringLiteral("看图纸"),Mode::Beads);
        viewBeads->setChecked(true);
        addMode(QStringLiteral("裁剪"),Mode::Crop);
        addMode(QStringLiteral("擦除"),Mode::Erase);
        addMode(QStringLiteral("恢复"),Mode::Restore);
        toolbar->addStretch();
        fitView=action(QStringLiteral("看全图"),[this]{canvas->fit();});
        toolbar->addWidget(fitView);
        auto show=button(QStringLiteral("按住看原图"));
        connect(show,&QPushButton::pressed,this,[this] {canvas->compare=true;canvas->update();});
        connect(show,&QPushButton::released,this,[this] {canvas->compare=false;canvas->update();});
        toolbar->addWidget(show);
        scene->addLayout(toolbar);

        canvas=new PatternCanvas;
        canvas->started=[this] {invalidate();};
        canvas->edited=[this] {queue();};
        scene->addWidget(canvas,1);
        hint=muted({}); hint->setWordWrap(true);
        auto guide=new QHBoxLayout;
        auto flat=new QCheckBox(QStringLiteral("色块预览"));
        flat->setObjectName("flatPreview");
        flat->setToolTip(QStringLiteral("隐藏豆孔和材质，检查眼睛、发丝和色块。图纸与用量不会改变。"));
        connect(flat,&QCheckBox::toggled,this,[this](bool on){
            canvas->flatPreview=on;
            if(canvas->mode!=Mode::Beads)viewBeads->click();
            canvas->update();
        });
        auto split=new QCheckBox(QStringLiteral("左右对比"));
        split->setObjectName("splitPreview");split->setChecked(true);
        split->setToolTip(QStringLiteral("拖动中线对比原图与实际豆子，双击画面复位"));
        connect(split,&QCheckBox::toggled,this,[this](bool on){
            canvas->divided=on;canvas->divider=.5;
            if(canvas->mode!=Mode::Beads)viewBeads->click();
            updateViewHint();
            canvas->update();
        });
        guide->addWidget(split);guide->addWidget(flat);
        guide->addWidget(hint,1);
        compactOptions=button(QStringLiteral("调整参数"));
        compactOptions->setObjectName("compactOptions");
        compactOptions->setCheckable(true);
        compactOptions->hide();
        guide->addWidget(compactOptions);
        connect(compactOptions,&QPushButton::toggled,this,[this]{reflow();});
        scene->addLayout(guide);

        brushPanel=new QWidget;
        auto brushes=new QHBoxLayout(brushPanel);
        brushes->setContentsMargins(0,0,0,0);
        auto diameter=new QSlider(Qt::Horizontal);
        diameter->setAccessibleName(QStringLiteral("画笔直径"));
        diameter->setRange(1,240);
        brushes->addWidget(new QLabel(QStringLiteral("笔径")));
        brushes->addWidget(diameter,1);
        auto px=new QLabel;
        brushes->addWidget(px);
        connect(diameter,&QSlider::valueChanged,this,[this,px](int v){
            canvas->brush=v; px->setText(QStringLiteral("%1 px").arg(v));canvas->update();
        });
        diameter->setValue(canvas->brush);
        undo=action(QStringLiteral("撤销一笔"),[this]{canvas->undoStroke();});
        clear=action(QStringLiteral("清除手修"),[this]{canvas->resetEdits();});
        brushes->addWidget(undo);brushes->addWidget(clear);
        scene->addWidget(brushPanel);
        body->addLayout(scene,1);

        panel=new QScrollArea;
        panel->setWidgetResizable(true);
        panel->setFrameShape(QFrame::NoFrame);
        panel->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        panel->setObjectName("importOptions");
        auto params=new QWidget;
        auto form=new QVBoxLayout(params);
        form->setSpacing(6); form->setContentsMargins(14,12,14,12);
        auto presetTitle=new QHBoxLayout;
        presetTitle->addWidget(section(QStringLiteral("拼豆效果")));
        presetTitle->addStretch();
        presetValue=muted({});
        presetValue->setObjectName("presetValue");
        presetTitle->addWidget(presetValue);
        form->addLayout(presetTitle);
        auto presets=new QHBoxLayout;
        presets->setSpacing(6);
        for(const auto& spec: presetOptions) {
            auto btn=action(spec.title,[this,spec] {
                configure(spec.length,spec.colors);
            });
            btn->setCheckable(true);
            btn->setProperty("preset",true);
            btn->setToolTip(QStringLiteral("长边 %1 格，最多 %2 色").arg(spec.length).arg(spec.colors));
            presets->addWidget(btn,1);
            presetButtons.push_back(btn);
        }
        form->addLayout(presets);
        auto methods=new QHBoxLayout;
        methods->addWidget(section("配色方式"));methods->addStretch();
        applied=muted({});applied->setObjectName("appliedStyle");
        methods->addWidget(applied);form->addLayout(methods);
        auto scheme=new QGridLayout;scheme->setSpacing(5);
        auto group=new QButtonGroup(this);
        const QStringList choices={"自动","插画优化","原图配色","固定色卡"};
        const QStringList hints={"按原图的线条与色块自动选择",
            "加强细线和深色轮廓，合并相近色块，适合卡通、插画和贴纸",
            "保留原图的光影和连续色调，适合真实照片","使用固定的 64 色拼豆色号"};
        for(int n=0;n<choices.size();n++){
            auto choice=action(choices[n],[this,n]{
                auto& cfg=canvas->settings;
                const auto next=n==0?IllustrationMode::Auto:n==1?IllustrationMode::On:IllustrationMode::Off;
                if(cfg.adaptive==(n!=3)&&cfg.illustration==next)return;
                cfg.adaptive=n!=3;cfg.illustration=next;queue();
            });
            choice->setCheckable(true);choice->setChecked(!n);choice->setToolTip(hints[n]);
            group->addButton(choice,n);
            scheme->addWidget(choice,n/2,n%2);
        }
        form->addLayout(scheme);
        suggestion=action({},[this]{
            const auto& current=canvas->preview;
            if(current.suggestedLength)
                configure(current.suggestedLength,current.suggestedColors);
        });
        suggestion->setObjectName("detailSuggestion");
        suggestion->setToolTip(QStringLiteral("当前配色损失较多细节，试试更多颜色。调整格数时，制作总量也会改变。"));
        suggestion->hide();
        // Keep the advice in the header so it remains reachable when the
        // options are scrolled and never shifts a button beneath the cursor.
        header->insertWidget(header->indexOf(change),suggestion);
        auto row=new QHBoxLayout;
        auto cutout=new QCheckBox(QStringLiteral("去背景"));
        cutout->setObjectName("removeBackground");
        cutout->setChecked(true);
        cutout->setToolTip(QStringLiteral("去除边缘相连的背景，保留手工修补"));
        connect(cutout,&QCheckBox::toggled,this,[this](bool on){
            canvas->settings.removeBackground=on;
            canvas->settings.maskCrop={}; queue();
        });
        row->addWidget(cutout);row->addStretch();
        auto more=button(QStringLiteral("更多调整"));
        more->setCheckable(true);
        more->setAccessibleName(QStringLiteral("更多调整，展开格数和颜色上限"));
        row->addWidget(more);
        form->addLayout(row);
        auto details=new QWidget;
        auto options=new QVBoxLayout(details);
        options->setSpacing(7);
        options->setContentsMargins(0,0,0,0);
        auto sizeRow=new QHBoxLayout;
        sizeRow->addWidget(section(QStringLiteral("长边格数")));
        sizeRow->addStretch();
        spin=new QSpinBox;
        spin->setRange(16,512);
        spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
        spin->setAlignment(Qt::AlignCenter);
        spin->setToolTip(QStringLiteral("输入 16 至 512 的整数，或用方向键调整"));
        spin->setAccessibleName(QStringLiteral("自定义长边格数"));
        spin->setMinimumWidth(80);
        sizeRow->addWidget(spin);
        options->addLayout(sizeRow);
        auto sizes=new QHBoxLayout;sizes->setSpacing(4);
        for(int length:{32,64,128,256,512}) {
            auto btn=action(QString::number(length),[this,length]{
                configure(length,canvas->settings.maxColors);
            });
            btn->setCheckable(true);
            sizes->addWidget(btn);
            sizeButtons.push_back(btn);
        }
        connect(spin,&QSpinBox::valueChanged,this,[this](int length) {
            configure(length,canvas->settings.maxColors);
        });
        options->addLayout(sizes);
        options->addWidget(section(QStringLiteral("颜色上限")));
        auto limits=new QHBoxLayout;
        limits->setSpacing(5);
        for(int count:{8,16,32,64}) {
            auto btn=action(QStringLiteral("%1 色").arg(count),[this,count] {
                configure(canvas->settings.longEdge,count);
            });
            btn->setCheckable(true);
            btn->setProperty("count",count);
            colorButtons.push_back(btn);
            limits->addWidget(btn,1);
        }
        options->addLayout(limits);
        details->hide();
        form->addWidget(details);
        connect(more,&QPushButton::toggled,details,&QWidget::setVisible);
        configure(canvas->settings.longEdge,canvas->settings.maxColors);
        form->addSpacing(2);
        form->addWidget(section(QStringLiteral("作品名称")));
        name=new QLineEdit; name->setMaxLength(48);
        name->setObjectName("patternName");
        name->setPlaceholderText(QStringLiteral("我的拼豆"));
        form->addWidget(name);
        auto cropButtons=new QHBoxLayout;
        resetCrop=action(QStringLiteral("完整范围"),[this] {
            canvas->settings.crop=canvas->source.rect();
            canvas->settings.maskCrop={};canvas->fit();queue();
        });
        trim=action(QStringLiteral("贴合主体"),[this] {
            if(canvas->settings.maskCrop.isEmpty()) canvas->settings.maskCrop=canvas->settings.crop;
            canvas->settings.crop=canvas->preview.bounds;canvas->fit();queue();
        });
        cropButtons->addWidget(resetCrop);cropButtons->addWidget(trim);
        form->addLayout(cropButtons);form->addSpacing(3);
        countsTitle=section(QStringLiteral("各色用量"));form->addWidget(countsTitle);
        quantities=new BeadCounts;
        form->addWidget(quantities);
        form->addStretch();
        panel->setWidget(params);
        body->addWidget(panel);
        main->addLayout(body,1);

        status=new QLabel;
        status->setObjectName("importStatus");
        status->setWordWrap(true); main->addWidget(status);
        auto footer=new QHBoxLayout;
        auto stats=new QVBoxLayout;
        stats->setSpacing(4);
        summary=section({});summary->setWordWrap(true);
        summary->setObjectName("importSummary");
        estimate=muted({});estimate->setWordWrap(true);
        estimate->setObjectName("importEstimate");
        stats->addWidget(summary); stats->addWidget(estimate);
        footer->addLayout(stats,1);
        auto cancel=action(QStringLiteral("取消"),[this]{reject();});
        cancel->setObjectName("importCancel");
        footer->addWidget(cancel);cancel->setMinimumWidth(70);
        submit=new QPushButton(QStringLiteral("开始制作"));
        submit->setObjectName("importSubmit");
        submit->setProperty("primary",true);submit->setMinimumWidth(104);
        submit->setAutoDefault(false);
        connect(submit,&QPushButton::clicked,this,[this]{save();});
        footer->addWidget(submit);main->addLayout(footer);

        delay.setSingleShot(true);
        connect(&delay,&QTimer::timeout,this,[this] {run();});
        setMinimumSize(390,348);
        auto screen=QGuiApplication::screenAt(QCursor::pos());
        if(!screen) screen=QGuiApplication::primaryScreen();
        resize(QSize(1016,714).boundedTo(screen->availableSize()-QSize(32,66)));
        reflow();
        load(path,memory);
    }

    ~ImportDialog() override { if(flag) flag->store(true); }
private:
    std::function<bool(const Pattern&)> onConfirm;
    PatternCanvas *canvas;
    QVBoxLayout *main,*scene;
    QHBoxLayout *toolbar;
    QBoxLayout *body;
    QScrollArea *panel;
    QLineEdit *name;
    QLabel *hint,*status,*countsTitle,*summary,*estimate,*presetValue,*local;
    QPushButton *undo,*clear,*trim,*resetCrop,*submit,*viewBeads,*fitView,*suggestion,*compactOptions;
    QLabel *applied=nullptr;
    QSpinBox *spin;
    struct Preset { QString title; int length,colors; };
    const std::array<Preset,3> presetOptions{{
        {QStringLiteral("轻松拼"),32,8},
        {QStringLiteral("均衡"),64,16},
        {QStringLiteral("精细"),128,32}
    }};
    QVector<QPushButton*> sizeButtons,colorButtons,presetButtons;
    QWidget *brushPanel;
    BeadCounts *quantities;
    QTimer delay;
    CancelFlag flag;
    quint64 revision=0,ready=0;
    bool running=false,queued=false;
    QString pendingFile;
    QImage pendingImage;
    std::shared_ptr<Cache> cache;

    void configure(int length,int colors) {
        // One paired change, one worker request. Crop and edit history are independent.
        auto& s=canvas->settings;
        const bool changed=s.longEdge!=length || s.maxColors!=colors;
        s.longEdge=length;
        s.maxColors=colors;
        if(spin->value()!=length) {
            const QSignalBlocker block(spin);
            spin->setValue(length);
        }
        bool custom=true;
        for(int i=0;i<presetButtons.size();++i) {
            const auto& preset=presetOptions[i];
            const bool selected=length==preset.length && colors==preset.colors;
            presetButtons[i]->setChecked(selected);
            if(selected) custom=false;
        }
        for(auto b:sizeButtons) b->setChecked(b->text().toInt()==length);
        for(auto b:colorButtons) b->setChecked(b->property("count").toInt()==colors);
        presetValue->setText((custom?QStringLiteral("自定义 · "):QString())+
                             QStringLiteral("%1 格 · 最多 %2 色").arg(length).arg(colors));
        if(changed) queue();
    }
    void resizeEvent(QResizeEvent* e) override {
        QDialog::resizeEvent(e);reflow();
    }
    void reflow() {
        const bool narrow=width()<760;
        const bool compact=height()<540;
        const bool shortView=height()<425;
        estimate->setVisible(!shortView);
        if(shortView)summary->setToolTip(estimate->text());
        main->setContentsMargins(compact?10:20,compact?8:16,compact?10:20,compact?9:18);
        main->setSpacing(compact?5:12);
        scene->setSpacing(compact?4:9);
        toolbar->setSpacing(width()<500?4:9);
        local->setVisible(width()>=550 || suggestion->isHidden());
        fitView->setVisible(canvas->mode==Mode::Beads && width()>=442);
        hint->setVisible(!compact);
        canvas->setToolTip(compact?hint->text():QString());
        body->setDirection(narrow?QBoxLayout::TopToBottom:QBoxLayout::LeftToRight);
        body->setSpacing(narrow?5:20);
        const bool flip=narrow&&compact;
        const bool editing=flip&&compactOptions->isChecked();
        compactOptions->setVisible(flip);
        compactOptions->setText(editing?"返回预览":"调整参数");
        canvas->setVisible(!editing);
        panel->setVisible(!flip||editing);
        body->setStretch(0,editing?0:1);
        body->setStretch(1,editing?1:0);
        const int minimum=shortView?60:90;
        panel->setMinimumSize(narrow?0:306,narrow?minimum:0);
        panel->setMaximumSize(narrow?QWIDGETSIZE_MAX:306,narrow&&!flip?std::clamp(height()-417,minimum,218):QWIDGETSIZE_MAX);
    }
    static QLabel* section(QString text) {
        auto label=new QLabel(text);label->setProperty("section",true);return label;
    }
    static QLabel* muted(QString text) {
        auto label=new QLabel(text);label->setProperty("muted",true);return label;
    }
    static QPushButton* button(QString text) {
        auto btn=new QPushButton(text);
        btn->setAutoDefault(false);btn->setProperty("segment",true);return btn;
    }
    QPushButton* action(QString text,std::function<void()> handler) {
        auto btn=button(text);
        connect(btn,&QPushButton::clicked,this,std::move(handler));return btn;
    }
    void updateViewHint(){
        hint->setText(canvas->divided?QStringLiteral("拖动中线对比，滚轮放大看细节。"):QStringLiteral("滚轮缩放，拖动画面看细节。"));
        canvas->setToolTip(height()<540?hint->text():QString());
    }
    void switchMode(Mode mode) {
        if(compactOptions->isChecked())compactOptions->setChecked(false);
        canvas->setMode(mode);
        fitView->setVisible(mode==Mode::Beads && width()>=442);
        brushPanel->setVisible(mode==Mode::Erase || mode==Mode::Restore);
        if(mode==Mode::Crop)
            hint->setText(QStringLiteral("拖动四角裁剪，拖动框内移动，滚轮可等比调整。"));
        else if(mode==Mode::Beads)
            updateViewHint();
        else
            hint->setText(QStringLiteral("在原图上涂抹，再点「看图纸」检查拼豆效果。"));
        canvas->setToolTip(height()<540?hint->text():QString());
    }
    void invalidate() {
        if(applied)applied->clear();
        ++revision;
        if(flag) flag->store(true);
        delay.stop(); queued=false;
        submit->setEnabled(false);trim->setEnabled(false);
        suggestion->setEnabled(false);
        countsTitle->setText(QStringLiteral("各色用量"));
        quantities->setEnabled(false);
        resetCrop->setEnabled(!canvas->source.isNull());
        undo->setEnabled(canvas->canUndo());
        clear->setEnabled(!canvas->settings.overrides.isEmpty());
    }
    void queue() {
        // Changing a preset while the file is decoding should not cancel the read.
        if(canvas->source.isNull()) return;
        invalidate();
        canvas->update();
        status->hide();
        summary->setText(QStringLiteral("正在生成图纸…"));
        estimate->clear();
        delay.start(120);
    }
    void load(const QString& path, const QImage& memory={}) {
        canvas->reset(); invalidate();
        suggestion->hide();
        local->show();
        pendingFile=path;
        pendingImage=memory;
        cache=std::make_shared<Cache>();
        switchMode(Mode::Beads);
        viewBeads->setChecked(true);
        name->clear();
        panel->verticalScrollBar()->setValue(0);
        summary->setText(QStringLiteral("正在读取图片…"));estimate->clear();
        countsTitle->setText(QStringLiteral("各色用量"));
        quantities->populate({});
        status->hide();run();
    }
    void run() {
        if(running) {queued=true;return;}
        running=true;
        flag=std::make_shared<std::atomic_bool>(false);
        auto watcher=new QFutureWatcher<Job>(this);
        const auto id=revision;
        connect(watcher,&QFutureWatcher<Job>::finished,this,[this,watcher,id] {
            watcher->deleteLater();
            running=false;
            if(id==revision) apply(watcher->result());
            if(queued) {queued=false;run();}
        });
        auto promise=std::make_shared<QPromise<Job>>();
        promise->start(); watcher->setFuture(promise->future());
        imagePool().start([promise,path=pendingFile,memory=pendingImage,source=canvas->source,settings=canvas->settings,
                           workerCache=cache,cancelled=flag]() mutable {
            Job result;
            if(!stopped(cancelled)) {
                if(source.isNull())
                    result.source=path.isEmpty() ? normalizeImage(std::move(memory),result.error,cancelled)
                                                 : decode(path,result.error,cancelled);
                else
                    result.preview=makePreview(source,settings,*workerCache,cancelled);
            }
            promise->addResult(std::move(result)); promise->finish();
        });
    }
    void apply(Job result) {
        pendingFile.clear();
        pendingImage={};
        if(canvas->source.isNull()) {
            if(result.source.isNull()) {
                summary->setText(QStringLiteral("无法导入，请换一张图片。"));
                status->setText(result.error);
                status->show(); return;
            }
            canvas->source=std::move(result.source);
            canvas->settings.crop=canvas->source.rect();
            canvas->update();
            summary->setText(QStringLiteral("正在生成图纸…"));
            run();
            return;
        }
        canvas->showPreview(std::move(result.preview));
        const auto& out=canvas->preview;
        const auto method=out.illustrationApplied?"插画优化":canvas->settings.adaptive?"原图配色":"固定色卡";
        applied->setText(canvas->settings.illustration==IllustrationMode::Auto
                         ?QStringLiteral("自动选用 · ")+method:QString());
        const auto& p=out.pattern;
        quantities->setEnabled(true);
        int n=out.total,k=quantities->populate(out);
        if(out.suggestedLength){
            suggestion->setText(out.suggestedLength==canvas->settings.longEdge
                ? QStringLiteral("保留更多层次 · 试用 %1 色").arg(out.suggestedColors)
                : QStringLiteral("细节较多 · 试用 %1 格 %2 色").arg(out.suggestedLength).arg(out.suggestedColors));
            suggestion->setEnabled(true);
        }
        suggestion->setVisible(out.suggestedLength>0);
        local->setVisible(width()>=550 || !out.suggestedLength);
        countsTitle->setText(QStringLiteral("各色用量   ·   %1 色").arg(k));
        summary->setText(QStringLiteral("%1 × %2 格    ·    %3 色    ·    %4 颗豆")
                             .arg(p.w).arg(p.h).arg(k).arg(n));
        if(n>0) {
            const int lo=(14*n+30*k+599)/600;
            const int hi=(26*n+80*k+599)/600;
            estimate->setText(QStringLiteral("约 %1–%2 分钟，按单颗手拼估算，不含熨烫和休息。").arg(lo).arg(hi));
            estimate->setToolTip(QStringLiteral("每颗按 1.4–2.6 秒，每色另计 3–8 秒。"));
        } else estimate->clear();
        QString note=out.warning;
        auto crop=canvas->settings.crop;
        if(n==0) note=QStringLiteral("这里还没有可拼的豆子。试试恢复笔画、取消去背景、放大裁剪范围或增加格数。");
        else if(qMax(crop.width(),crop.height())<canvas->settings.longEdge)
            note+=QStringLiteral(" 局部清晰度有限，建议减少格数或换一张更大的图片。");
        status->setText(note.trimmed());status->setVisible(!note.isEmpty());
        ready=revision;
        submit->setEnabled(n>0);
        resetCrop->setEnabled(true);
        trim->setEnabled(!out.bounds.isEmpty() && crop!=out.bounds);
    }
    void save() {
        if(!submit->isEnabled() || revision!=ready || !canvas->preview.total) return;
        submit->setEnabled(false);
        auto pattern=canvas->preview.pattern;
        pattern.name=name->text().trimmed();
        if(pattern.name.isEmpty()) pattern.name=QStringLiteral("我的拼豆");
        if(onConfirm && !onConfirm(pattern)) {
            status->setText(QStringLiteral("未能保存。请检查可用空间和写入权限后重试。"));
            status->show();
            submit->setEnabled(revision==ready);
            return;
        }
        selection=std::move(pattern);accept();
    }
};
} // namespace

std::optional<Pattern> pattern_processing::previewImage(QWidget* parent,const QString& file,
                                                      std::function<bool(const Pattern&)> onConfirm) {
    ImportDialog dialog(parent,file,{},std::move(onConfirm));
    if(dialog.exec()!=QDialog::Accepted) return std::nullopt;
    return std::move(dialog.selection);
}

std::optional<Pattern> pattern_processing::previewImage(QWidget* parent,const QImage& image,
                                                      std::function<bool(const Pattern&)> onConfirm) {
    ImportDialog dialog(parent,{},image,std::move(onConfirm));
    if(dialog.exec()!=QDialog::Accepted) return std::nullopt;
    return std::move(dialog.selection);
}

std::optional<Pattern> importPattern(QWidget* parent,std::function<bool(const Pattern&)> onConfirm) {
    const auto file=pickImage(parent);
    if(file.isEmpty()) return std::nullopt;
    return pattern_processing::previewImage(parent,file,std::move(onConfirm));
}
