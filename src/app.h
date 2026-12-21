#pragma once
#include "board.h"
#include "store.h"
#include "dock.h"
#include "pattern.h"

namespace ui {
inline QLabel* label(QString s,QString object={}){
    auto x=new QLabel(s);x->setTextFormat(Qt::PlainText);x->setObjectName(object);return x;
}
inline QPushButton* button(QString text,QString style={},std::function<void()> action={}){
    auto b=new QPushButton(text);b->setObjectName(style);b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor);
    if(action)QObject::connect(b,&QPushButton::clicked,b,[action]{action();});
    return b;
}
inline QHBoxLayout* row(QVBoxLayout* layout,int spacing=8){
    auto h=new QHBoxLayout;h->setSpacing(spacing);layout->addLayout(h);return h;
}
class Panel:public QDialog {
    QPoint delta;
public:
    QVBoxLayout *body;
    Panel(QString title,int width=488);
    int run();
protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* e) override{delta=e->globalPosition().toPoint()-pos();}
    void mouseMoveEvent(QMouseEvent* e) override{if(e->buttons()&Qt::LeftButton)move(e->globalPosition().toPoint()-delta);}
};
QPushButton* tile(const Work& work,int side,std::function<void()> remove);
QWidget* artWell(const Work& work,int side,bool sample,bool celebrate);
bool confirm(QString title,QString message,QString action,bool danger=false);
void warn(QString message);
QString sheet();
}

class Studio:public QObject {
    Store store;
    QSettings prefs;
    Board board;
    Dock dock;
    QSystemTrayIcon tray;
    QMenu menu;
    QTimer pending;
    QHash<QString,QWidget*> displays;
    Entry cur;
    QString celebrationId;
    bool importing=false;
    void enableImages(QWidget *window, QDialog *chooser=nullptr);
    qint64 total=0;
    float volume=.42f;
    bool dirty=false,failed=false,showOnly=false,closing=false;
    bool active() const{return !cur.work.id.isEmpty();}
    void changed(int credit,Sound sound);
    void saveSoon();
    bool commit(Entry &e);
    bool flush();
    void choose();
    bool create(const Pattern& p,const Work *practice=nullptr);
    void bind(Entry e);
    void tools();
    void settings();
    void finish();
    void seal();
    void album(QString first={});
    bool deleteWork(const QString& id);
    bool detail(QString id);
    void arrange(Entry &e);
    void updateDisplay(const Entry &e);
    void loadDisplays();
    void mode(bool display);
    void syncDockOwner();
    void raiseWorkspace();
    bool eventFilter(QObject *obj, QEvent *event) override;
    void top(bool on);
    void resumeLast();
    void quit();
    void backup();
    void restore();
    void tip(QString s);
    bool guard();
    void watchScreen(QScreen*);
public:
    Studio();
    ~Studio() override;
    bool open(const QString& root);
    void wake();
    int smoke(const QString& dir);
};
