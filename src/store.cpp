#include "store.h"
#include <sqlite3.h>
#include <cmath>
namespace {
using Bytes=QByteArray;
struct Query {
    sqlite3_stmt* s=nullptr;
    Query(sqlite3* db,const char* sql){sqlite3_prepare_v2(db,sql,-1,&s,nullptr);}
    ~Query(){sqlite3_finalize(s);}
    void text(int i,const QString& v){auto b=v.toUtf8();sqlite3_bind_text(s,i,b.constData(),b.size(),SQLITE_TRANSIENT);}
    void blob(int i,const Bytes& v){sqlite3_bind_blob(s,i,v.constData(),v.size(),SQLITE_TRANSIENT);}
    void val(int i,qint64 n){sqlite3_bind_int64(s,i,n);}
    bool row(){return sqlite3_step(s)==SQLITE_ROW;}
    bool done(){return sqlite3_step(s)==SQLITE_DONE;}
    qint64 num(int i){return sqlite3_column_int64(s,i);}
    Bytes bytes(int i){return Bytes(static_cast<const char*>(sqlite3_column_blob(s,i)),sqlite3_column_bytes(s,i));}
    QString str(int i){return QString::fromUtf8(bytes(i));}
};
Bytes rgb(const Pattern& x){
    QByteArray a;for(auto c:x.palette){a.append(char(c.red()));a.append(char(c.green()));a.append(char(c.blue()));}
    return a.mid(3);
}
QJsonObject meta(const Entry &e){
    const auto& w=e.work; const auto& p=w.pattern;const auto& z=e.art;auto q=w.boardRect;
    return {{"id",w.id},{"name",p.name},{"w",p.w},{"h",p.h},{"stage",int(w.stage)},
      {"paper",w.paper},{"peel",w.peel},{"cap",w.tool.cap},{"tip",w.tool.tip},{"color",w.tool.color},{"dir",w.tool.dir},{"held",w.tool.held},
      {"s",w.cell},{"cx",w.center.x()},{"cy",w.center.y()},{"x",q.x()},{"y",q.y()},{"bw",q.width()},{"bh",q.height()},
      {"customBw",w.customBoardSize.width()},{"customBh",w.customBoardSize.height()},
      {"display",z.visible},{"top",z.pinned},{"screen",z.monitor},{"nx",z.nx},{"ny",z.ny},{"zoom",z.scale},{"rotation",z.angle}};
}
bool hasHeat(Stage stage){return stage!=Stage::Editing && stage!=Stage::Finished;}
bool validDimensions(const Pattern& p){
    return p.w>=1 && p.w<=512 && p.h>=1 && p.h<=512;
}
// Both live edits and backup rows use the same rules. A misplaced bead may
// have the wrong colour, but never occupies a hole or lacks its first credit.
bool validWork(const Work& w){
    const auto& p=w.pattern;
    if(!validDimensions(p) || QUuid(w.id).isNull() || p.name.size()>256 ||
       p.palette.size()!=65 || w.stage<Stage::Editing || w.stage>Stage::Finished)return false;
    const int n=p.w*p.h;
    if(p.target.size()!=n || w.placed.size()!=n || w.credited.size()!=n ||
       (hasHeat(w.stage) && w.heat.size()!=n))return false;
    bool any=false;
    for(int k=0;k<n;k++){
        const auto target=uchar(p.target[k]), bead=uchar(w.placed[k]);
        if(target>64 || bead>64 || (!target && (bead || w.credited.at(k))) ||
           (bead && !w.credited.at(k)) || (target && !bead && w.stage!=Stage::Editing))return false;
        any|=target!=0;
    }
    const auto& t=w.tool;
    return any && std::find(Caps.begin(),Caps.end(),t.cap)!=Caps.end() &&
           std::find(Tips.begin(),Tips.end(),t.tip)!=Tips.end() && t.held<=t.cap &&
           t.held>=0 && t.color>=0 && t.color<=64 && (!t.held || t.color) && t.dir>=0 && t.dir<4;
}
bool databasePath(const QString& root,const QString& path){
    // Resolve an existing file as well as a still absent WAL or SHM sidecar
    // reached through a directory alias. Windows / macOS may fold case.
    const QFileInfo out(path);
    const auto candidate=out.exists() ? out.canonicalFilePath()
        : QDir(out.dir().canonicalPath()).filePath(out.fileName());
    const auto base=QDir(QDir(root).canonicalPath()).filePath("studio.sqlite");
    for(const auto suffix:{"","-shm","-wal","-journal"})
        if(candidate.compare(base+suffix,Qt::CaseInsensitive)==0)return true;
    return false;
}
Bytes grid(const Work& w){
    Bytes b=w.placed;
    b.append(w.credited.bits(),(w.credited.size()+7)/8);
    if(hasHeat(w.stage))b.append(w.heat);
    return b;
}
Entry decode(const QJsonObject& j,const Bytes& target,const Bytes& colors,const Bytes& data,qint64 rev){
    Entry e;auto& w=e.work;auto& p=w.pattern;
    e.revision=rev;w.id=j["id"].toString();p.name=j["name"].toString();p.w=j["w"].toInt();p.h=j["h"].toInt();
    if(!validDimensions(p)||colors.size()!=192||rev<=0)return {};
    w.stage=Stage(j["stage"].toInt(-1));
    int n=p.w*p.h,nb=(n+7)/8;
    if(target.size()!=n||data.size()!=n+nb+(hasHeat(w.stage)?n:0))return {};
    p.target=target;
    p.palette.append(QColor(Qt::transparent));
    for(int i=0;i<192;i+=3)p.palette.append(QColor(uchar(colors[i]),uchar(colors[i+1]),uchar(colors[i+2])));
    w.placed=data.left(n);w.credited=QBitArray::fromBits(data.constData()+n,n);
    w.heat=hasHeat(w.stage)?data.mid(n+nb):Bytes(n,0);
    w.tool={j["cap"].toInt(-1),j["tip"].toInt(-1),j["dir"].toInt(-1),j["color"].toInt(-1),j["held"].toInt(-1)};
    if(!validWork(w))return {};
    w.paper=qBound(0.,j["paper"].toDouble(),1.);w.peel=qBound(0.,j["peel"].toDouble(),1.);
    w.cell=qBound(0.,j["s"].toDouble(),64.);
    w.center={qBound(-1.,j["cx"].toDouble(),double(p.w)),qBound(-1.,j["cy"].toDouble(),double(p.h))};
    w.boardRect=QRect(qBound(-50000,j["x"].toInt(),50000),qBound(-50000,j["y"].toInt(),50000),qBound(0,j["bw"].toInt(),16384),qBound(0,j["bh"].toInt(),16384));
    const QSize custom(j["customBw"].toInt(),j["customBh"].toInt());
    if(!custom.isEmpty())w.customBoardSize=custom.boundedTo(QSize(16384,16384));
    e.art={j["display"].toBool()&&w.stage==Stage::Finished,j["top"].toBool(),j["screen"].toString(),
           qBound(0.,j["nx"].toDouble(),1.),qBound(0.,j["ny"].toDouble(),1.),qBound(.1,j["zoom"].toDouble(1.),6.),std::fmod(j["rotation"].toDouble(),360.)};
    return e;
}
}
Work newWork(const Pattern& p){
    if(!validDimensions(p))return {};
    Work w;w.id=QUuid::createUuid().toString(QUuid::WithoutBraces);
    w.pattern=p;int n=p.w*p.h;w.placed=Bytes(n,0);w.credited.resize(n);w.heat=Bytes(n,0);return w;
}
Store::~Store(){if(db)sqlite3_close_v2(db);}
bool Store::exec(const char* sql){
    if(sqlite3_exec(db,sql,nullptr,nullptr,nullptr)==SQLITE_OK)return true;
    error=QString::fromUtf8(sqlite3_errmsg(db));return false;
}
bool Store::commit(bool ok){
    if(ok&&exec("COMMIT"))return true;
    if(error.isEmpty())error=QString::fromUtf8(sqlite3_errmsg(db));
    exec("ROLLBACK");return false;
}
bool Store::open(const QString& root){
    dir=root;error.clear();
    if(!QDir().mkpath(dir+"/snapshots")){error="无法建立本地作品库目录";return false;}
    auto path=dir+"/studio.sqlite"; bool existed=QFileInfo(path).size()>0;
    if(sqlite3_open_v2(path.toUtf8().constData(),&db,SQLITE_OPEN_READWRITE|SQLITE_OPEN_CREATE|SQLITE_OPEN_FULLMUTEX,nullptr)!=SQLITE_OK){error="无法打开作品库";return false;}
    sqlite3_busy_timeout(db,1500);
    if(existed){
        Query q(db,"PRAGMA user_version");
        if(!q.row()||q.num(0)!=1){error="作品库版本不兼容，已保留原文件。";return false;}
    }
    if(!exec("PRAGMA trusted_schema=OFF;PRAGMA journal_mode=WAL;PRAGMA synchronous=FULL;PRAGMA foreign_keys=ON;BEGIN IMMEDIATE;"))return false;
    return commit(exec("CREATE TABLE IF NOT EXISTS works(id TEXT PRIMARY KEY, rev INTEGER, stamp INTEGER, name TEXT, stage INTEGER, qty INTEGER,goal INTEGER,visible INTEGER, meta BLOB,target BLOB,colors BLOB);"
      "CREATE TABLE IF NOT EXISTS grids(id TEXT PRIMARY KEY REFERENCES works ON DELETE CASCADE, data BLOB);"
      "CREATE INDEX IF NOT EXISTS recent ON works(stamp DESC);CREATE TABLE IF NOT EXISTS profile(id INTEGER PRIMARY KEY,total INTEGER NOT NULL);"
      "INSERT OR IGNORE INTO profile VALUES(1,0);PRAGMA user_version=1;"));
}
qint64 Store::total(){Query q(db,"SELECT total FROM profile WHERE id=1");return q.row()?q.num(0):0;}
QList<Row> Store::list(){
    QList<Row> rows;
    Query q(db,"SELECT id,name,qty,goal,stage,visible FROM works ORDER BY stamp DESC,rowid DESC");
    while(q.row())rows.append(Row{q.str(0),q.str(1),int(q.num(2)),int(q.num(3)),Stage(q.num(4)),q.num(5)!=0});
    return rows;
}
Entry Store::get(QString id){
    Query q(db,"SELECT meta,target,colors,data,rev FROM works JOIN grids USING(id) WHERE works.id=?");q.text(1,id);
    if(!q.row())return {};
    auto e=decode(QJsonDocument::fromJson(q.bytes(0)).object(),q.bytes(1),q.bytes(2),q.bytes(3),q.num(4));
    if(e.work.id!=id)return {};
    return e;
}
bool Store::insert(const Entry& e){
    const auto& w=e.work;
    Query q(db,"INSERT INTO works VALUES(?,?,?,?,?,?,?,?,?,?,?)");
    q.text(1,w.id);q.val(2,1);q.val(3,QDateTime::currentMSecsSinceEpoch());q.text(4,w.pattern.name);q.val(5,int(w.stage));q.val(6,w.count());q.val(7,w.goal());q.val(8,e.art.visible);
    q.blob(9,QJsonDocument(meta(e)).toJson(QJsonDocument::Compact));q.blob(10,w.pattern.target);q.blob(11,rgb(w.pattern));
    if(!q.done())return false;
    Query a(db,"INSERT INTO grids VALUES(?,?)");a.text(1,w.id);a.blob(2,grid(w));return a.done();
}
bool Store::write(const Entry& e,qint64 all){
    error.clear();const auto& w=e.work;
    if(!validWork(w)||e.revision<0||all<0||all>(qint64(1)<<52)){error="图纸数据不完整";return false;}
    if(!exec("BEGIN IMMEDIATE"))return false;
    if(!e.revision){
        if(!insert(e))return commit(false);
    }else{
        Query q(db,"UPDATE works SET rev=rev+1,stamp=?,stage=?,qty=?,visible=?,meta=?,name=? WHERE id=? AND rev=?");
        q.val(1,QDateTime::currentMSecsSinceEpoch());q.val(2,int(w.stage));q.val(3,w.count());q.val(4,e.art.visible);q.blob(5,QJsonDocument(meta(e)).toJson(QJsonDocument::Compact));q.text(6,w.pattern.name);q.text(7,w.id);q.val(8,e.revision);
        if(!q.done()||sqlite3_changes(db)!=1){error="作品已更新，请重新打开";return commit(false);}
        Query g(db,"UPDATE grids SET data=? WHERE id=?");g.blob(1,grid(w));g.text(2,w.id);
        if(!g.done()||sqlite3_changes(db)!=1)return commit(false);
    }
    Query a(db,"UPDATE profile SET total=max(total,?) WHERE id=1");a.val(1,all);
    return commit(a.done());
}
bool Store::remove(const QString& id){
    error.clear();if(!exec("BEGIN IMMEDIATE"))return false;
    Query q(db,"DELETE FROM works WHERE id=?");q.text(1,id);return commit(q.done()&&sqlite3_changes(db)==1);
}
bool Store::backup(const QString& path){
    QSaveFile out(path);error.clear();
    if(databasePath(dir,path)||!out.open(QIODevice::WriteOnly)){error="无法写入这个位置";return false;}
    QCryptographicHash hash(QCryptographicHash::Sha256);
    auto line=[&](QByteArray b){b+='\n';hash.addData(b);return out.write(b)==b.size();};
    if(!line("BEADSTUDIO/1 "+QByteArray::number(total())))return false;
    auto rows=list();std::reverse(rows.begin(),rows.end());
    for(const auto& row:rows){
        auto e=get(row.id);if(e.work.id.isEmpty()){error="原作品损坏，已中止备份";return false;}
        auto j=meta(e);j["map"]=QString::fromLatin1(e.work.pattern.target.toBase64());j["rgb"]=QString::fromLatin1(rgb(e.work.pattern).toBase64());j["grid"]=QString::fromLatin1(grid(e.work).toBase64());
        if(!line(QJsonDocument(j).toJson(QJsonDocument::Compact)))return false;
    }
    if(out.write(hash.result().toHex())!=64||!out.commit()){error=out.errorString();return false;}
    return true;
}
bool Store::snapshot(bool daily){
    QString prefix=daily?"daily-":"safe-";QDir d(dir+"/snapshots");
    auto tag=QDateTime::currentDateTime().toString(daily?"yyyyMMdd":"yyyyMMdd-hhmmss-zzz");
    const auto path=d.filePath(prefix+tag+".beadbackup");
    if(daily&&QFileInfo::exists(path))return true;
    if(!backup(path))return false;
    auto files=d.entryList({prefix+"*.beadbackup"},QDir::Files|QDir::NoSymLinks,QDir::Name|QDir::Reversed);
    for(int i=daily?3:2;i<files.size();++i)if(QRegularExpression(R"(^(daily-\d{8}|safe-\d{8}-\d{6}-\d{3})\.beadbackup$)").match(files[i]).hasMatch())d.remove(files[i]);
    return true;
}
bool Store::restore(const QString& path,bool inspectOnly){
    error="备份格式或校验不正确，作品库没有改变。";
    QFile f(path);if(!f.open(QIODevice::ReadOnly)||f.size()<79)return false;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    auto b=f.readLine(64);if(!b.startsWith("BEADSTUDIO/1 "))return false;
    bool parsed=false;auto sum=b.mid(13).trimmed().toLongLong(&parsed);if(!parsed||sum<0||sum>qint64(1)<<52)return false;
    hash.addData(b);
    if(!inspectOnly){
        if(!snapshot()||!exec("BEGIN IMMEDIATE"))return false;
        if(!exec("DELETE FROM works"))return commit(false);
    }
    QSet<QUuid> ids;
    auto bad=[&]{if(!inspectOnly)commit(false);error="备份无效，已保留原作品。";return false;};
    while(f.bytesAvailable()>64){
        auto row=f.readLine(2000000);if(!row.endsWith('\n'))return bad();hash.addData(row);
        const auto j=QJsonDocument::fromJson(row).object();
        auto data=[&](const char* key){return Bytes::fromBase64(j[key].toString().toLatin1(),Bytes::AbortOnBase64DecodingErrors);};
        auto e=decode(j,data("map"),data("rgb"),data("grid"),1);
        const QUuid id(e.work.id);
        if(id.isNull()||ids.contains(id)||(!inspectOnly&&!insert(e)))return bad();
        ids.insert(id);
    }
    if(hash.result().toHex()!=f.readAll())return bad();
    backupCount=ids.size();backupTotal=sum;error.clear();
    if(inspectOnly)return true;
    Query a(db,"UPDATE profile SET total=? WHERE id=1");a.val(1,sum);return commit(a.done());
}
