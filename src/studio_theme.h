#pragma once
#include <QString>

// The import dialog also lives in bead_core. Keep the common skin independent
// of Studio so it is available when the dialog runs in isolation.
namespace StudioTheme {
inline QString sheet() {
    return QStringLiteral(R"(
QWidget { color:#463b32; font-size:14px; }
QDialog#sheet { background:transparent; }
QWidget#body { background:#fffbf2; border:1px solid #e1d1bb; border-radius:16px; }
QLabel { background:transparent; }
QLabel#title, QLabel[heading="true"] { color:#493727; font-size:20px; font-weight:700; }
QLabel#minor, QLabel[muted="true"] { color:#756757; font-size:12px; }
QLabel#head { color:#5e452f; font-size:15px; font-weight:600; }
QLabel#note, QFrame#well {
    background:qlineargradient(x1:0,y1:0,x2:.08,y2:1,stop:0 #f5ede0,stop:.12 #faf4e9,stop:1 #fffaf0);
    border:1px solid #e8dbca; border-bottom-color:#fffdf7; border-radius:14px;
}
QLabel#note { padding:11px; color:#655441; }
QLabel#badge { padding:4px 10px; border-radius:9px; color:#365a54; background:#daeae2; }
QPushButton {
    color:#684829;
    background:qlineargradient(x1:0,y1:0,x2:.12,y2:1,stop:0 #fffffa,stop:.10 #fff9eb,stop:.78 #ffe8c9,stop:1 #f7d7af);
    border:1px solid #e3c9a4; border-top-color:#eee2c9; border-bottom:2px solid #d7b083;
    border-radius:10px; min-height:22px; padding:5px 11px 6px; font-weight:500;
}
QPushButton:hover {background:#fff4df; border-color:#cba06c;}
QPushButton:checked, QPushButton#primary, QPushButton[primary="true"] {
    background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #608d83,stop:.15 #4a8077,stop:1 #2d645e);
    color:white; border-color:#32665e; border-top-color:#7da798; border-bottom-color:#1e4c45; font-weight:600;
}
QPushButton:checked:hover, QPushButton#primary:hover, QPushButton[primary="true"]:hover {background:#356d66;}
QPushButton#danger { color:white; background:#b7443e; border-color:#9a3d36; }
QPushButton#danger:hover { background:#a2352e; }
QPushButton#link { color:#346b61; background:transparent; border:1px solid transparent; padding:6px; }
QPushButton#close { font-size:18px; color:#896749; background:#f7ecda; border:1px solid #ecddc4; border-radius:14px; padding:0; }
QPushButton#link:hover, QPushButton#close:hover { background:#f4e2c7; color:#603d23; }
QPushButton#tile { border-radius:14px; padding:0; border:1px solid #eaddc8; background:#fffdf9; }
QPushButton#tile:hover { border-color:#be925e; background:#fff7e8; }
QPushButton#toolChoice { font-size:13px; min-height:41px; padding:4px 3px; }
QPushButton:focus, QPushButton#tile:focus, QPushButton#link:focus, QPushButton#primary:focus, QPushButton#danger:focus { border-color:#55958a; }
QPushButton:pressed, QPushButton#tile:pressed { background:#f1d7af; border-color:#c9aa82; padding-top:7px; padding-bottom:4px; }
QPushButton#primary:pressed, QPushButton[primary="true"]:pressed { background:#275d56; }
QPushButton#danger:pressed { background:#981d30; }
QPushButton#deleteWork {
    color:#a4322c; background:#fffaf7; padding:0; font-size:13px; font-weight:600;
    border:1px solid #dfa69a; border-bottom:2px solid #ca8778; border-radius:10px;
}
QPushButton#deleteWork:hover, QPushButton#deleteWork:focus { background:#ffe4dc; border-color:#b7443e; }
QPushButton#deleteWork:pressed { background:#ffd0c4; border-color:#a2302c; padding:1px 0 0; }
QPushButton:disabled, QPushButton#primary:disabled, QPushButton[primary="true"]:disabled, QPushButton#link:disabled {
    color:#857765; background:#f3ede3; border-color:#ece1d2;
}
QPushButton#category { background:transparent; border:0; border-radius:0; border-bottom:2px solid transparent; color:#75644e; padding:4px 3px 7px; font-size:15px; }
QPushButton#category:checked { color:#2e5a54; border-bottom-color:#45887b; font-weight:700; }
QPushButton#category:hover, QPushButton#category:focus { color:#376c60; }
QPushButton#library { padding:5px 12px; }
QPushButton#pager { padding:0; border-radius:7px; min-height:24px; font-size:20px; }
QPushButton#galleryView { padding:4px 10px; color:#305e56; background:#e4eee6; border:0; font-size:12px; border-radius:7px; }
QPushButton#galleryView:focus, QPushButton#galleryView:hover {background:#cedfd2;}
QCheckBox { spacing:7px; padding:4px; }
QCheckBox:focus { color:#386e64; }
QLineEdit, QSpinBox {
    color:#453624; background:#fffdfa; border:1px solid #dfccad; border-top-color:#cab592;
    border-radius:8px; padding:6px 8px; selection-background-color:#3b7469; selection-color:white;
}
QLineEdit:focus, QSpinBox:focus { border-color:#45887b; }
QSlider::groove:horizontal { height:6px; background:#e7dcc9; border-radius:3px; }
QSlider::sub-page:horizontal { border-radius:3px; background:#509184; }
QSlider::handle:horizontal { width:16px; margin:-6px 0; border-radius:8px; border:1px solid #b68a5a; background:qradialgradient(cx:.3,cy:.25,radius:.7,fx:.3,fy:.23,stop:0 #ffffff,stop:.35 #ffedcf,stop:1 #e8bd84); }
QMenu { color:#543e2d; background:#fffcf4; border:1px solid #dfd1b9; padding:5px; }
QMenu::item { padding:7px 22px; border-radius:6px; }
QMenu::item:selected { color:#2e6156; background:#e3eee7; }
QMenu::item:disabled { color:#847665; }
QMenu::separator { height:1px; margin:4px 8px; background:#eadecb; }
QToolTip { color:#fffdf4; background:#463830; border:1px solid #524537; padding:6px; }
QScrollBar:vertical { width:9px; margin:0; background:transparent; }
QScrollBar::handle:vertical { min-height:24px; border-radius:4px; background:#d2b992; }
QScrollBar::handle:vertical:hover { background:#af8e63; }
QScrollBar::sub-line:vertical, QScrollBar::add-line:vertical { height:0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background:transparent; }
)");
}
}
