#include "store.h"
#include <sqlite3.h>
#include <cstdio>
#include <cstdlib>

#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"%s:%d  %s\n",__FILE__,__LINE__,#x); \
    std::exit(1); } } while(false)

namespace {
Pattern sample() {
    Pattern p;
    p.name=QStringLiteral("星星 · 第 1 张");
    p.w=17;p.h=15;
    p.target=QByteArray(p.w*p.h,1);
    p.target[0]=0;
    p.target[p.target.size()-1]=64;
    p.palette.push_back(QColor(Qt::transparent));
    for(int i=1;i<=64;++i)p.palette.push_back(QColor(i,255-i,100));
    return p;
}

void query(const QString& root,const char* sql) {
    sqlite3* handle=nullptr;
    const auto file=(root+"/studio.sqlite").toUtf8();
    CHECK(sqlite3_open_v2(file.constData(),&handle,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK);
    CHECK(sqlite3_exec(handle,sql,nullptr,nullptr,nullptr)==SQLITE_OK);
    CHECK(sqlite3_close(handle)==SQLITE_OK);
}

QByteArray read(const QString& path) {
    QFile file(path);
    CHECK(file.open(QIODevice::ReadOnly));
    return file.readAll();
}

void write(const QString& path,const QByteArray& bytes) {
    QFile file(path);
    CHECK(file.open(QIODevice::WriteOnly));
    CHECK(file.write(bytes)==bytes.size());
}

void assertUnchanged(Store& db,const Entry& saved,qint64 expected) {
    const auto after=db.get(saved.work.id);
    CHECK(!after.work.id.isEmpty() && after.revision==saved.revision);
    CHECK(after.work.placed==saved.work.placed && after.work.credited==saved.work.credited);
    CHECK(db.total()==expected);
}

void editing(const QString& root) {
    Store db;
    CHECK(db.open(root) && db.total()==0 && db.list().isEmpty());
    Entry e;
    e.work=newWork(sample());
    const auto id=e.work.id;
    CHECK(!id.isEmpty() && !e.work.count() && e.work.goal()==254);
    CHECK(db.write(e,0));
    CHECK(!db.write(e,100));  // duplicate creation cannot change the total
    CHECK(db.total()==0 && db.list().size()==1);
    e=db.get(id);
    CHECK(e.revision==1 && e.work.pattern.palette==sample().palette);
    CHECK(e.work.customBoardSize.isEmpty());
    const auto stale=e;
    e.work.placed[254]=char(1); // deliberately different from the template
    e.work.credited.setBit(254);
    e.work.tool.color=1;
    e.work.tool.held=1;
    e.work.cell=14.75;
    e.work.center={8.25,9.75};
    e.work.boardRect=QRect(-450,120,320,280);
    e.work.customBoardSize=QSize(320,280);
    CHECK(db.write(e,1));
    e=db.get(id);
    CHECK(e.revision==2 && e.work.count()==1 && e.work.credited.at(254));
    CHECK(e.work.placed[254]==1 && e.work.tool.color==1 && e.work.tool.held==1);
    CHECK(e.work.center==QPointF(8.25,9.75) && e.work.cell==14.75);
    CHECK(e.work.boardRect==QRect(-450,120,320,280));
    CHECK(e.work.customBoardSize==QSize(320,280));
    CHECK(!db.write(stale,500));
    CHECK(!db.error.isEmpty());
    assertUnchanged(db,e,1);

    // Inject a failure during the final profile update, after both board
    // records have been modified. SQLite must roll all three records back.
    query(root,"CREATE TRIGGER stop_last BEFORE UPDATE ON profile "
               "BEGIN SELECT RAISE(ABORT,'simulated full disk'); END;");
    Entry changed=e;
    changed.work.placed[1]=1;
    changed.work.credited.setBit(1);
    CHECK(!db.write(changed,2));
    assertUnchanged(db,e,1);
    query(root,"DROP TRIGGER stop_last;");
    CHECK(db.write(changed,2));

    // Restart clears beads, but occupied cells retain their first-use flag.
    e=db.get(id);
    e.work.placed.fill(0);
    e.work.tool={};
    CHECK(db.write(e,0));
    e=db.get(id);
    CHECK(e.work.count()==0 && e.work.credited.count(true)==2 && db.total()==2);
    e.work.placed[254]=64;
    CHECK(db.write(e,2));
    CHECK(db.total()==2);
    Entry copy;
    copy.work=newWork(e.work.pattern);
    const auto copyId=copy.work.id;
    CHECK(copyId!=id && db.write(copy,2));
    CHECK(db.list().size()==2 && db.get(copyId).work.credited.count(true)==0);
    CHECK(db.get(id).work.count()==1);
    CHECK(db.remove(copyId) && db.list().size()==1 && db.total()==2);
    CHECK(db.get(copyId).work.id.isEmpty() && !db.remove(copyId));

    // Fail closed on invalid data. A rejected update must leave both the
    // saved board and the permanent count untouched.
    const auto saved=db.get(id);
    for(int test=0;test<8;++test){
        auto invalid=saved;
        auto& w=invalid.work;
        switch(test) {
        case 0: w.pattern.target[3]=65;break;
        case 1: w.placed[254]=char(255);break;
        case 2: w.placed[0]=1;w.credited.setBit(0);break;
        case 3: w.credited.clearBit(254);break;
        case 4: w.pattern.palette.removeLast();break;
        case 5: w.tool.held=3;break;
        case 6: w.pattern.target.fill(0);break;
        case 7: w.stage=Stage::Finished;break;
        }
        CHECK(!db.write(invalid,150));
        assertUnchanged(db,saved,2);
    }
}

void finish(Entry& e,Stage stage) {
    auto& w=e.work;
    for(int i=0;i<w.pattern.target.size();++i) {
        if(!w.pattern.target[i])continue;
        w.placed[i]=w.pattern.target[i];
        w.credited.setBit(i);
        w.heat[i]=char(230);
    }
    w.stage=stage;
    w.paper=1;
    if(stage==Stage::Finished) {
        w.peel=1;
        e.art={true,true,QStringLiteral("副屏"),.2,.65,2.5,-17};
    }
}

void backup(const QString& root) {
    Store db;
    CHECK(db.open(root));
    CHECK(db.list().size()==1 && db.total()==2);
    auto e=db.get(db.list().first().id);
    CHECK(e.work.count()==1 && e.work.credited.count(true)==2);
    finish(e,Stage::Finished);
    CHECK(db.write(e,254));
    Entry mid;
    mid.work=newWork(e.work.pattern);
    finish(mid,Stage::Heating);
    auto missing=mid; missing.work.heat.clear();
    CHECK(!db.write(missing,508));
    CHECK(db.write(mid,508));
    CHECK(db.get(mid.work.id).work.heat==mid.work.heat);
    CHECK(db.get(e.work.id).art.monitor==e.art.monitor);
    for(auto suffix:{"","-wal","-shm","-journal"})
        CHECK(!db.backup(root+"/STUDIO.SQLITE"+suffix));
    CHECK(db.snapshot(true) && db.snapshot(true));
    QDir snapshots(root+"/snapshots");
    CHECK(snapshots.entryList({"daily-*.beadbackup"}).size()==1);
    const auto good=root+"/保存.beadbackup";
    CHECK(db.backup(good));
    CHECK(db.restore(good,true));
    CHECK(db.backupCount==2 && db.backupTotal==508);

    // The inspected backup must not modify the live database. Make the live
    // copy intentionally different to detect partial restores on failure.
    CHECK(db.remove(e.work.id));
    auto preserved=db.get(mid.work.id);
    CHECK(db.restore(good,true));
    CHECK(db.list().size()==1);
    const auto broken=root+"/broken.beadbackup";
    auto data=read(good);
    auto verifyBad=[&](const QByteArray& bytes){
        write(broken,bytes);
        CHECK(!db.restore(broken,true));
        CHECK(!db.restore(broken,false));
        CHECK(db.list().size()==1 && !db.error.isEmpty());
        assertUnchanged(db,preserved,508);
    };
    verifyBad(data.left(data.size()-5));
    auto damaged=data;
    damaged[damaged.size()-1]=data.back()=='0' ? '1' : '0';
    verifyBad(damaged);
    // Recalculate checksums to test semantic rejection, not just hashing.
    auto signedRows=[](const QList<QByteArray>& rows) {
        auto bytes=rows.join('\n')+'\n';
        return bytes+QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex();
    };
    auto rows=data.split('\n');
    CHECK(rows.size()==4);
    rows.removeLast();
    verifyBad(signedRows({rows[0],rows[1],rows[1]}));
    auto heating=QJsonDocument::fromJson(rows[2]).object();
    CHECK(heating["stage"].toInt()==int(Stage::Heating));
    auto grid=QByteArray::fromBase64(heating["grid"].toString().toLatin1());
    grid.chop(1);
    heating["grid"]=QString::fromLatin1(grid.toBase64());
    rows[2]=QJsonDocument(heating).toJson(QJsonDocument::Compact);
    verifyBad(signedRows(rows));

    CHECK(db.restore(good));
    CHECK(db.list().size()==2 && db.total()==508);
    auto recovered=db.get(e.work.id);
    CHECK(recovered.work.stage==Stage::Finished && recovered.art.visible && recovered.art.pinned);
    CHECK(recovered.art.scale==2.5 && recovered.art.angle==-17 && recovered.art.nx==.2);
    CHECK(recovered.work.pattern.palette==e.work.pattern.palette);
    CHECK(db.get(mid.work.id).work.heat==mid.work.heat);
    CHECK(!snapshots.entryList({"safe-*.beadbackup"}).isEmpty());
}

void futureSchema(const QString& root) {
    query(root,"PRAGMA user_version=9001;");
    const auto file=root+"/studio.sqlite";
    const auto original=read(file);
    {
        Store db;
        CHECK(!db.open(root) && !db.error.isEmpty());
    }
    CHECK(read(file)==original);
}
}

int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);
    QTemporaryDir temp;
    CHECK(temp.isValid());
    auto root=temp.filePath(QStringLiteral("临时库"));
    editing(root);
    backup(root);
    futureSchema(root);
    return 0;
}
