#pragma once
#include <QtWidgets>
#include <functional>
#include <algorithm>
#include <array>
#include <cstdint>

// All colour IDs in the grid are 1..64. Zero is always transparent.
struct Pattern {
    QString name;
    int w=0, h=0;
    QByteArray target;  // 1 byte per cell, row-major
    QVector<QColor> palette; // size 65, [0]=transparent
};
struct Tool {
    int cap=1;     // 1 = tweezers
    int tip=1;     // requested length
    int dir=0;     // right,down,left,up
    int color=0;   // last selected
    int held=0;
};
enum class Stage : int { Editing, Covering, Heating, Peeling, Lifting, Finished };
struct Work {
    QString id;
    Pattern pattern;
    QByteArray placed; // byte per cell
    QBitArray credited; // per cell
    Tool tool;
    Stage stage=Stage::Editing;
    QByteArray heat; // byte per cell 0..255
    double paper=0, peel=0; // fraction
    double cell=0; // 0 auto-fit
    QPointF center{-1,-1}; // grid coordinates
    QRect boardRect; // logical global
    QSize customBoardSize; // invalid means fit to the available desktop
    int count() const {return placed.size()-placed.count(char(0));}
    int goal() const {return pattern.target.size()-pattern.target.count(char(0));}
    bool full() const {return goal()>0 && count()==goal();}
};
enum class Sound { Load, Place, Pick, Paper, Iron, Peel, Lift, Unlock };
inline constexpr std::array<int,10> Caps{1,2,3,4,5,6,7,8,12,16};
inline constexpr std::array<int,10> CapNeed{0,50,150,300,500,800,1200,1800,3000,5000};
inline constexpr std::array<int,6> Tips{1,2,3,4,6,8};
inline constexpr std::array<int,6> TipNeed{0,500,1500,3000,6000,10000};
