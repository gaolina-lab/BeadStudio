#pragma once
#include "model.h"
#include <memory>

// The dock occupies its own frameless window; no desktop-wide event filters.
class Dock final : public QWidget {
public:
    Dock();
    ~Dock() override;
    void bind(Work *work);
    void refresh();
    QRect area() const;
    void collapse(bool);
    bool collapsed() const;
    void setPinned(bool pinned);
    void glow();
    void resetPosition();
    std::function<void()> create, tools, album, settings, finish, areaChanged, loaded;
    std::function<void(bool)> folded, pinRequested;
protected:
    void paintEvent(QPaintEvent*) override;
    bool event(QEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
private:
    struct State;
    std::unique_ptr<State> d;
};

QPixmap flowerIcon(int size);
void playSound(Sound sound, float volume);
