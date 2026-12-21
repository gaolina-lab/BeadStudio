#pragma once
#include "model.h"
#include <deque>
#include <memory>

// A null placed array means “preview the complete target”. Finished art is
// tightly cropped with transparency, independent of the editing transform.
QImage renderBeads(const Pattern& p, const QByteArray& placed, int maxSide, bool finished);
// Unfused beads on transparent backing, without pegs or guides. Keep the
// complete pattern rectangle for a comparison slider. Tight adds shadow space.
QImage renderLooseBeads(const Pattern& p,const QByteArray& placed,int maxSide,bool tight=false,
                        bool onPaper=false);

class Board : public QWidget {
public:
    Board();
    ~Board() override;
    void bind(Work* w, QRect available);
    void setArea(QRect available);
    void refresh();
    void fit();
    void inspect(bool sameColor=false);
    void advanceFinish();
    void undo();
    void rotateTip();
    void returnHeld();
    void cancelGesture();
    bool canImport() const;

    std::function<void(int, Sound)> changed;
    std::function<void()> viewChanged;
    std::function<void()> lift;
    std::function<void(QString)> hint;
    bool reduced = false;

protected:
    bool event(QEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void keyReleaseEvent(QKeyEvent*) override;
    void closeEvent(QCloseEvent*) override;

private:
    struct Cache;
    std::unique_ptr<Cache> cache;
    struct Edit {
        Tool before;
        std::array<int,8> cell{};
        int count = 0;
        char picked = 0;
    };
    std::deque<Edit> history;
    Work *work = nullptr;
    QRect area;
    QPointF origin;
    enum class Action { None, Edit, Move, Resize, Pan, Cover, Heat, Peel, Lift };
    Action action = Action::None;
    QPointF pointer{-1000,-1000}, pressGlobal, dragStart, lastHeat;
    QPoint pressCell;
    QRect startFrame;
    QPoint resizeCorner;
    QPointF resizeCenter;
    double resizeRatio=1;
    bool overview = false, hovering = false;
    Stage stage = Stage::Editing;
    double startFraction = 0, paperTravel = 1;
    QPushButton *compareBefore, *takePiece;
    bool showingBefore=false;
    int heated = 0, heatGoal = 0, focusCell = -1;
    QRectF viewport() const;
    QRectF plateRect() const;
    QRectF gridRect() const;
    QRect clampFrame(QPointF topLeft,QSize size) const;
    QPoint cornerAt(QPointF pos) const;
    void resizeFromCorner(QPointF delta);
    double fitScale() const;
    void setView(double scale,QPointF localOrigin);
    void restoreView(QPointF center,double ratio=0);
    void zoom(QPointF globalPos, double steps);
    QPoint hit(QPointF pos) const;
    bool canPlace(QPoint cell,int index,int offset) const;
    void apply(QPoint cell);
    void heatSegment(QPointF a, QPointF b);
    void updateSheet(QPointF p);
    QRectF paperTrack() const;
    bool paperHit(QPointF pt) const;
    void cuePaper();
    void layoutFinishButtons();
    void compareFinish(bool before);
    void invalidate(int index);
    void updatePointer(QPointF pos);
    void resetStage();
    void bounce(QRectF region);
    void animateTweezers(int gesture);
    void stopTweezers();
    void drawBounce(QPainter&);
    void drawGrid(QPainter&, QRectF grid, double scale, QRect clip);
    void drawFinish(QPainter&);
    void drawHover(QPainter&);
};
