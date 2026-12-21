#pragma once
#include "model.h"
struct sqlite3;

struct Placement {
    bool visible=false,pinned=false;
    QString monitor;
    double nx=.5,ny=.5,scale=1,angle=0;
};
struct Entry {
    Work work;
    Placement art;
    qint64 revision=0;
};
struct Row {
    QString id,name;
    int count=0,goal=0;
    Stage stage=Stage::Editing;
    bool visible=false;
};
class Store {
    sqlite3* db=nullptr;
    bool exec(const char* sql);
    bool insert(const Entry& e);
    bool commit(bool ok);
public:
    QString dir,error;
    ~Store();
    bool open(const QString& root);
    qint64 total();
    QList<Row> list();
    Entry get(QString id);
    bool write(const Entry& entry,qint64 total);
    bool remove(const QString& id);
    bool backup(const QString& file);
    bool snapshot(bool daily=false);
    bool restore(const QString& file, bool inspectOnly=false);
    int backupCount=0;
    qint64 backupTotal=0;
};
Work newWork(const Pattern& p);
