#include "pattern_illustration.h"
#include <cmath>

namespace pattern_processing::illustration {
namespace {
bool cancelled(const CancelFlag& flag) {
    return flag && flag->load(std::memory_order_relaxed);
}
int luminance(const uchar* p) {return qGray(p[0],p[1],p[2]);}
int range(const uchar* a,const uchar* b) {
    return std::max({std::abs(int(a[0])-b[0]),std::abs(int(a[1])-b[1]),std::abs(int(a[2])-b[2])});
}
float ramp(float low,float high,float value) {
    return std::clamp((value-low)/(high-low),0.f,1.f);
}
struct Pool {
    float r=0,g=0,b=0,m=0;
    void add(const uchar* p,float weight) {
        r+=weight*p[0];g+=weight*p[1];b+=weight*p[2];m+=weight;
    }
    QRgb rgb() const {return qRgb(qRound(r/m),qRound(g/m),qRound(b/m));}
};
QRgb blend(QRgb a,QRgb b,float t) {
    return qRgb(qRound(qRed(a)+(qRed(b)-qRed(a))*t),
                qRound(qGreen(a)+(qGreen(b)-qGreen(a))*t),
                qRound(qBlue(a)+(qBlue(b)-qBlue(a))*t));
}
int gap(QRgb a,QRgb b) {
    int r=qRed(a)-qRed(b),g=qGreen(a)-qGreen(b),bl=qBlue(a)-qBlue(b);
    return r*r+g*g+bl*bl;
}
// A sticker drawn in a few solid inks should not consume most of its
// palette on antialiasing. Only trust a short list that explains almost
// every opaque sample. Keep shaded drawings on the continuous path.
QVector<QRgb> flatColors(const QImage& image,QRect area,const CancelFlag& flag) {
    QVector<Pool> bins(4096);
    const int step=std::max(1,std::max(area.width(),area.height())/384);
    int n=0;
    for(int y=area.top();y<=area.bottom();y+=step){
        if(cancelled(flag))return {};
        const auto row=image.constScanLine(y);
        for(int x=area.left();x<=area.right();x+=step){
            const auto p=row+4*x;
            if(p[3]<192)continue;
            bins[((p[0]>>4)<<8)|(p[1]&240)|(p[2]>>4)].add(p,1);++n;
        }
    }
    if(n<256)return {};
    QVector<int> keys;
    for(int i=0;i<bins.size();++i)if(bins[i].m>=n*.002f)keys.append(i);
    std::sort(keys.begin(),keys.end(),[&](int a,int b){
        return bins[a].m==bins[b].m?a<b:bins[a].m>bins[b].m;
    });
    QVector<QRgb> colors;
    int explained=0;
    for(int key:keys){
        const auto rgb=bins[key].rgb();
        bool same=false;
        for(auto c:colors)if(gap(c,rgb)<=22*22){same=true;break;}
        if(!same){
            if(colors.size()>=9||bins[key].m<n*.005f)continue;
            colors.push_back(rgb);
        }
        explained+=int(bins[key].m);
    }
    if(explained<n*.88f||colors.size()<2)return {};
    return colors;
}
}

Traits inspect(const QImage& image,QRect area,const CancelFlag& flag) {
    // Large uniform regions and a smaller number of distinct transitions
    // favour drawings. Natural textures have more mid-strength transitions.
    const int step=std::max(1,std::max(area.width(),area.height())/384);
    const int offset=std::max(1,std::max(area.width(),area.height())/700);
    int count=0,exact=0,flat=0,edges=0,ink=0;
    for(int y=area.top()+offset;y<=area.bottom()-offset;y+=step) {
        if(cancelled(flag))return {};
        const auto line=image.constScanLine(y);
        const auto up=image.constScanLine(y-offset);
        const auto down=image.constScanLine(y+offset);
        for(int x=area.left()+offset;x<=area.right()-offset;x+=step) {
            const auto p=line+4*x;
            if(p[3]<128)continue;
            const auto l=p-4*offset,r=p+4*offset,t=up+4*x,b=down+4*x;
            if(std::min({l[3],r[3],t[3],b[3]})<128)continue;
            const int d=std::max({range(p,l),range(p,r),range(p,t),range(p,b)});
            ++count;flat+=d<=3;exact+=!d;edges+=d>=64;ink+=d>=64&&luminance(p)<64;
        }
    }
    if(count<50)return {};
    const bool drawing=(flat>.56*count && edges>.013*count) ||
                       (exact>.18*count && edges>.005*count);
    // Use an existing ink colour only when the alpha silhouette is already
    // consistently outlined. Never add a generic black border to a photograph.
    Pool border;
    int edgeCount=0;
    if(drawing)for(int y=area.top();y<=area.bottom();++y){
        if(cancelled(flag))return {};
        const auto row=image.constScanLine(y);
        const auto above=image.constScanLine(std::max(y-1,area.top()));
        const auto below=image.constScanLine(std::min(y+1,area.bottom()));
        for(int x=area.left()+1;x<area.right();++x) {
            auto p=row+x*4;
            if(p[3]<128 || std::min({p[-1],p[7],above[4*x+3],below[4*x+3]})>=128)continue;
            ++edgeCount;
            const auto* edge=p;
            for(auto sample:{p-4,p+4,above+4*x,below+4*x})
                if(sample[3]>=128 && luminance(sample)<luminance(edge))edge=sample;
            if(luminance(edge)<116)border.add(edge,1);
        }
    }
    const auto contour=edgeCount>=20&&border.m>.68f*edgeCount ? border.rgb() : 0;
    Traits out{drawing,ink>.012*count,flat>.60*count,contour,{}};
    if(drawing&&out.flat&&exact>.06*count&&!out.boldInk)out.paints=flatColors(image,area,flag);
    return out;
}

// Recover a sub-cell-width connection only when two separate raster islands
// have a continuous source-pixel path after masking and manual erasure.
static void connectStrokes(const QImage& image,QRect area,int w,int h,
                           QVector<QRgb>& cells,const CancelFlag& flag) {
    if(!cells.contains(0))return;
    const int width=area.width(),height=area.height();
    if(width<=w||height<=h||qint64(width)*height>2048*2048)return;
    // First label the existing 8-connected grid. The common case (one
    // silhouette) stops here: there is no reason to thicken an outline.
    constexpr int maxIslands=64;
    const auto occupied=cells;
    QVector<uchar> island(w*h);
    int n=0;
    QVector<int> q;
    for(int start=0;start<w*h;++start){
        if(!occupied.at(start)||island[start])continue;
        if(++n>maxIslands)return;
        q.clear();q.push_back(start);island[start]=uchar(n);
        for(int k=0;k<q.size();++k){
            if(!(k%4096)&&cancelled(flag))return;
            const int i=q.at(k),x=i%w,y=i/w;
            for(int j=std::max(0,y-1);j<=std::min(y+1,h-1);++j)
            for(int z=std::max(0,x-1);z<=std::min(x+1,w-1);++z){
                const int to=j*w+z;
                if(!island[to]&&occupied.at(to)){island[to]=uchar(n);q.push_back(to);}
            }
        }
    }
    if(n<2||cancelled(flag))return;
    // Use source-pixel centres in the actual crop, not an expanded grid
    // outline. Label a wave from each island; walk only 4-connected opaque
    // pixels in omitted cells. No interpolation across an alpha gap.
    auto map=[](int dim,int size){
        QVector<int> result(dim);
        for(int i=0;i<dim;++i) result[i]=(2*i+1)*size/(2*dim);
        return result;
    };
    const auto xs=map(width,w),ys=map(height,h);
    auto cell=[&](int v){return xs[v%width]+ys[v/width]*w;};
    auto pixel=[&](int v){return image.constScanLine(area.top()+v/width)+4*(area.left()+v%width);};
    const int d[]={1,-1,width,-width};
    QVector<uchar> owner(width*height),back(width*height);
    q.clear();
    const int cap=std::min(width*height,512*1024);
    auto seed=[&](int a,int b){
        if(owner[a]||pixel(a)[3]<128||pixel(b)[3]<128)return;
        owner[a]=island[cell(a)];q.push_back(a);
    };
    auto edge=[&](int a,int b){
        const bool x=occupied.at(cell(a)),y=occupied.at(cell(b));
        if(x!=y)seed(x?a:b,x?b:a);
    };
    for(int x=1;x<width;++x)if(xs[x]!=xs[x-1]){
        if(cancelled(flag)||q.size()>cap)return;
        for(int i=x;i<width*height;i+=width)edge(i-1,i);
    }
    for(int y=1;y<height;++y)if(ys[y]!=ys[y-1]){
        if(cancelled(flag)||q.size()>cap)return;
        for(int i=width*y;i<width*(y+1);++i)edge(i-width,i);
    }
    std::array<int,maxIslands+1> groups{};
    for(int k=0;k<=n;++k)groups[k]=k;
    auto root=[&](int id){while(id!=groups[id])id=groups[id];return id;};
    // A cut may lie inside an otherwise occupied endpoint cell. Follow
    // the seed locally until it reaches a solid anchor, not just a detached
    // fragment. Limit this check to occupied cells in its 3 x 3 neighbourhood.
    auto attached=[&](int start){
        const int x=start%width,y=start/width;
        const int sx=(width+w-1)/w,sy=(height+h-1)/h;
        std::array<int,9> reached{};
        QBitArray seen((4*sx+1)*(4*sy+1));
        auto index=[&](int v){return (v/width-y+2*sy)*(4*sx+1)+(v%width-x+2*sx);};
        QVector<int> local{start};
        seen.setBit(index(start));
        for(int k=0;k<local.size();++k){
            if(!(k%1024)&&cancelled(flag))return false;
            const int v=local.at(k);
            const int xx=xs[v%width]-xs[x],yy=ys[v/width]-ys[y];
            if(++reached[(yy+1)*3+xx+1]*2*w*h>=width*height)return true;
            for(int delta:d){
                const int to=v+delta;
                if(to<0||to>=owner.size()||(delta==1&&to%width==0)||(delta==-1&&v%width==0))continue;
                if(!occupied.at(cell(to))||std::abs(xs[to%width]-xs[x])>1||std::abs(ys[to/width]-ys[y])>1)continue;
                const int bit=index(to);
                if(seen.testBit(bit)||pixel(to)[3]<128)continue;
                seen.setBit(bit);local.append(to);
            }
        }
        return false;
    };
    std::array<std::array<bool,maxIslands+1>,maxIslands+1> examined{};
    int links=0;
    auto join=[&](int a,int b){
        const int left=root(owner[a]),right=root(owner[b]);
        if(left==right||examined[owner[a]][owner[b]])return;
        examined[owner[a]][owner[b]]=examined[owner[b]][owner[a]]=true;
        QVector<int> path;
        while(back[a]){path.append(a);a+=d[back[a]-1];}
        while(back[b]){path.append(b);b+=d[back[b]-1];}
        if(path.isEmpty()||!attached(a)||!attached(b))return;
        // Veto a route that would also join a third shape at grid resolution.
        int last=-1;
        for(int v:path){
            const int i=cell(v);
            if(i==last)continue;
            last=i;
            const int x=i%w,y=i/w;
            for(int j=std::max(0,y-1);j<=std::min(y+1,h-1);++j)
            for(int z=std::max(0,x-1);z<=std::min(x+1,w-1);++z){
                const int label=root(island[j*w+z]);
                if(label && label!=left && label!=right)return;
            }
        }
        for(int v:path) {
            const int i=cell(v);
            if(cells.at(i))continue;
            const auto pt=pixel(v);
            cells[i]=qRgb(pt[0],pt[1],pt[2]);island[i]=uchar(left);
        }
        groups[right]=left;
        ++links;
    };
    for(int k=0;k<q.size()&&links+1<n;++k){
        if(!(k%1024)&&(cancelled(flag)||q.size()>cap))return;
        const int v=q.at(k);
        for(int z=0;z<4;++z){
            const int to=v+d[z];
            if(to<0||to>=owner.size()||(z==0&&to%width==0)||(z==1&&v%width==0))continue;
            if(owner[to]){
                if(owner[to]!=owner[v])join(v,to);
                continue;
            }
            if(occupied.at(cell(to))||pixel(to)[3]<128)continue;
            owner[to]=owner[v];back[to]=uchar((z^1)+1);
            q.push_back(to);
        }
    }
}

void resample(const QImage& image,QRect area,int w,int h,const Traits& traits,
              QVector<QRgb>& cells,const CancelFlag& flag) {
    const int width=area.width(),height=area.height();
    if(width<=w || height<=h)return;
    const int rx=std::max(1,qRound(.48*width/w)),ry=std::max(1,qRound(.48*height/h));
    const auto original=cells;
    struct Ridge {QRgb pigment=0;float power=0,area=0;int normal=0;};
    QVector<Ridge> lines(cells.size());
    for(int j=0;j<h;++j){
        if(cancelled(flag))return;
        const int t=j*height,b=t+height;
        for(int i=0;i<w;++i){
            const int index=j*w+i;
            const auto mean=original.at(index);
            if(!mean)continue;
            const int yMean=qGray(mean);
            const int l=i*width,r=l+width;
            Pool low,high,ink,glint,detail;
            float weightedContrast=0;
            float normals[4]{};
            const bool sketch=traits.recommended&&!traits.flat;
            int surround=yMean;
            if(sketch) {
                int total=0,light=0;
                for(int yy=std::max(0,j-1);yy<=std::min(j+1,h-1);++yy)
                for(int xx=std::max(0,i-1);xx<=std::min(i+1,w-1);++xx){
                    const auto c=original.at(yy*w+xx);
                    if(!c)continue;
                    const int a=(yy==j?2:1)*(xx==i?2:1);
                    light+=qGray(c)*a;total+=a;
                }
                surround=light/total;
            }
            for(int y=t/h;y<=(b-1)/h;++y) {
                const auto row=image.constScanLine(y+area.top())+area.left()*4;
                const auto above=image.constScanLine(std::max(0,y-ry)+area.top())+area.left()*4;
                const auto below=image.constScanLine(std::min(height-1,y+ry)+area.top())+area.left()*4;
                const int dy=std::min(b,(y+1)*h)-std::max(t,y*h);
                for(int x=l/w;x<=(r-1)/w;++x) {
                    const auto p=row+4*x;
                    if(!p[3])continue;
                    const int dx=std::min(r,(x+1)*w)-std::max(l,x*w);
                    const float mass=float(dx*dy)*p[3];
                    const int v=luminance(p);
                    (v<yMean?low:high).add(p,mass);
                    if(sketch)detail.add(p,mass*std::min(80,std::abs(v-surround)));
                    const bool bright=v>189 && v-yMean>60;
                    if(!bright && (yMean-v<16 || v>178))continue;
                    // A dark feature supported by lighter pixels on opposite sides
                    // is likely to be a line. A one-sided step is simply a boundary.
                    auto level=[](const uchar* a){return a[3]<128?255:luminance(a);};
                    const int left=4*std::max(0,x-rx),right=4*std::min(width-1,x+rx);
                    if(bright) {
                        // A white island inside dark ink, unlike the white
                        // area just outside a pupil, can be an eye reflection.
                        if(std::max(level(row+left),level(row+right))<150 &&
                           std::max(level(above+4*x),level(below+4*x))<150)glint.add(p,mass);
                        continue;
                    }
                    const int test[]={std::min(level(row+left),level(row+right)),
                        std::min(level(above+4*x),level(below+4*x)),
                        std::min(level(above+left),level(below+right)),
                        std::min(level(above+right),level(below+left))};
                    const int contrast=*std::max_element(test,test+4)-v;
                    if(contrast>24) {
                        ink.add(p,mass);
                        weightedContrast+=mass*contrast;
                        for(int k=0;k<4;++k)normals[k]+=mass*std::max(0,test[k]-v);
                    }
                }
            }
            if(!low.m || !high.m)continue;
            const auto dark=low.rgb(),light=high.rgb();
            const auto total=low.m+high.m;
            float contrast=qGray(light)-qGray(dark);
            const auto strength=ramp(17,56,contrast)*ramp(.0,.36,std::abs(low.m-high.m)/total);
            auto c=blend(mean,low.m>high.m?dark:light,.87f*strength);
            if(sketch && detail.m) {
                // A small, bounded boost for pencil lines, without forcing
                // continuous-tone shading into the heavier comic treatment.
                cells[index]=blend(mean,detail.rgb(),.64f);
                continue;
            }
            if(glint.m>total*.04f && yMean<155) {
                c=blend(c,glint.rgb(),.92f*ramp(.025,.11,glint.m/total));
            } else if(ink.m>0){
                const auto ridge=ramp(24,traits.boldInk?118:76,weightedContrast/ink.m);
                const auto coverage=ramp(.027,.158,ink.m/total);
                const int normal=int(std::max_element(normals,normals+4)-normals);
                lines[index]={ink.rgb(),ridge*coverage,weightedContrast/total,normal};
            }
            cells[index]=blend(mean,c,traits.boldInk ? 1.f : traits.flat ? .73f : .28f);
        }
    }
    // A dark outline can land just outside the 50% alpha cut-off. Look half
    // a cell further for actual colour evidence; don't outline a pale cutout
    // or the edge of a new hole just because the rest of the image has ink.
    auto nearbyInk=[&](int x,int y) {
        const int top=std::max(0,y*height/h-ry),bottom=std::min(height,(y+1)*height/h+ry);
        const int left=std::max(0,x*width/w-rx),right=std::min(width,(x+1)*width/w+rx);
        const int cutoff=qGray(traits.contour)+26;
        for(int yy=top;yy<bottom;++yy){
            const auto row=image.constScanLine(yy+area.top())+area.left()*4;
            for(int xx=left;xx<right;++xx)
                if(row[xx*4+3]>=128 && luminance(row+xx*4)<=cutoff)return true;
        }
        return false;
    };
    for(int y=0;y<h;++y)for(int x=0;x<w;++x) {
        if(!x && cancelled(flag))return;
        int i=y*w+x;
        if(!original.at(i))continue;
        const auto& line=lines.at(i);
        if(traits.contour && ((x>0&&!original.at(i-1))||(x+1<w&&!original.at(i+1))||
            (y>0&&!original.at(i-w))||(y+1<h&&!original.at(i+w))) && nearbyInk(x,y)){
            const float strength=traits.boldInk ? .76f : .56f;
            cells[i]=blend(original.at(i),traits.contour,strength);
            continue;
        }
        if(!line.power)continue;
        float strength=line.power;
        if(x>0&&x+1<w&&y>0&&y+1<h){
            const int axes[]={1,w,w+1,w-1};
            const int d=axes[line.normal];
            const float peak=std::max(lines.at(i-d).area,lines.at(i+d).area);
            if(line.area<peak*.86f)strength*=.21f;
            else if(peak<3 && line.area>12 && qGray(original.at(i))-qGray(line.pigment)>118)
                strength=std::max(strength,.94f);
        }
        // A short isolated dark accent (mouth, nostril) would otherwise be
        // averaged into a pale face, so allow it a stronger local contrast.
        const bool mark=strength>.8f && qGray(original.at(i))-qGray(line.pigment)>150;
        const float weight=mark ? .81f : traits.boldInk ? .66f : traits.flat ? .71f : .39f;
        cells[i]=blend(cells.at(i),line.pigment,weight*strength);
    }
    connectStrokes(image,area,w,h,cells,flag);
    if(traits.paints.isEmpty()||cancelled(flag))return;
    // Resolve a blended boundary using only pigments present in this cell.
    // A global nearest paint could turn a cream/brown mix into pink blush.
    const auto& paints=traits.paints;
    for(int y=0;y<h;++y){
        if(cancelled(flag))return;
        for(int x=0;x<w;++x){
            const int i=y*w+x;
            const auto rgb=cells.at(i);
            if(!rgb)continue;
            const int l=x*width,r=l+width,t=y*height,b=t+height;
            float support[9]{},total=0;
            for(int v=t/h;v<=(b-1)/h;++v) {
                const auto row=image.constScanLine(v+area.top())+4*area.left();
                const int dy=std::min(b,(v+1)*h)-std::max(t,v*h);
                for(int u=l/w;u<=(r-1)/w;++u){
                    const auto p=row+u*4;
                    if(p[3]<128)continue;
                    const float weight=float(dy*(std::min(r,(u+1)*w)-std::max(l,u*w)))*p[3];
                    total+=weight;
                    const auto pixel=qRgb(p[0],p[1],p[2]);
                    int nearest=-1,delta=22*22;
                    for(int k=0;k<paints.size();++k){
                        int d=gap(pixel,paints[k]);
                        if(d<delta){nearest=k;delta=d;}
                    }
                    if(nearest>=0)support[nearest]+=weight;
                }
            }
            if(!total)continue;
            float recognized=0;
            for(float amount:support)recognized+=amount;
            int best=recognized>total*.52f?3*256*256:112*112;
            for(int k=0;k<paints.size();++k){
                const auto pigment=paints[k];
                const auto d=gap(pigment,rgb);
                if(d<best&&(support[k]>total*.075f||d<14*14)){
                    cells[i]=pigment;best=d;
                }
            }
        }
    }
}

void consolidate(Pattern& p,const Traits& traits,const CancelFlag& flag) {
    int paletteDistance[65][65]{};
    for(int i=1;i<=64;++i)for(int j=1;j<i;++j) {
        auto a=p.palette.at(i),b=p.palette.at(j);
        int r=a.red()-b.red(),g=a.green()-b.green(),bl=a.blue()-b.blue();
        paletteDistance[i][j]=paletteDistance[j][i]=(r*r+g*g+bl*bl)/3;
    }
    auto before=p.target;
    for(int y=0;y<p.h;++y){
        if(cancelled(flag))return;
        for(int x=0;x<p.w;++x){
            const int i=y*p.w+x,id=before.at(i);
            if(!id)continue;
            int counts[65]{};
            for(int j=std::max(0,y-1);j<=std::min(p.h-1,y+1);++j)
            for(int k=std::max(0,x-1);k<=std::min(p.w-1,x+1);++k)
                if(j!=y||k!=x)++counts[int(before.at(j*p.w+k))];
            if(counts[id]>=2)continue;
            // One true paint surrounded by a solid field can be the entire
            // pupil or a decorative dot. It is not a blended transition.
            if(!traits.paints.isEmpty()&&traits.paints.contains(p.palette.at(id).rgb()))continue;
            int best=id,score=99999;
            for(int alt=1;alt<=64;++alt){
                if(alt==id||counts[alt]<2+counts[id]*2)continue;
                int gap=paletteDistance[id][alt];
                const int maxDelta=traits.flat?(counts[id]?22:44):(counts[id]?9:15);
                if(gap>maxDelta*maxDelta)continue;
                const auto cost=gap-42*counts[alt];
                if(cost<score){score=cost;best=alt;}
            }
            p.target[i]=char(best);
        }
    }
}
} // namespace pattern_processing::illustration
