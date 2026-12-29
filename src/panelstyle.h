/**
 * @file src/panelstyle.h
 * @brief 功能：定义桌面控制台的色彩、边框和控件状态。
 * @author Codex
 * @date 2026-12-24
 * CopyRight (C) Asmade
 */

#ifndef PANELSTYLE_H
#define PANELSTYLE_H

#include <QString>

inline QString panelStyle(){
    return QStringLiteral(R"(
QWidget {color:#252c36}
QWidget#page, QScrollArea {background:#f3f5f7; border:none}
QWidget#header {background:white; border-bottom:1px solid #dfe5eb}
QFrame#card {background:white; border:1px solid #dfe5eb; border-radius:12px}
QFrame#rule {background:#e6ebf1; border:none}
QLabel#title {font-size:16px; font-weight:bold}
QLabel#muted {color:#536378; font-size:13px}
QPushButton, QComboBox, QSpinBox {
    border:1px solid #d1dbe6; border-radius:6px; background:white;
    padding:0 9px; min-height:32px; font-size:13px
}
QPushButton:hover, QComboBox:hover {border-color:#e98e52; color:#ba551e}
QPushButton:pressed {background:#fff0e4}
QPushButton:focus, QSpinBox:focus, QComboBox:focus {border-color:#d67537}
QPushButton#primary {color:white; background:#d67537; border-color:#d67537}
QPushButton#primary:hover {background:#bd602a}
QPushButton#pbMonitoring, QPushButton#pbLighting,
QPushButton#pbDiagnostics, QPushButton#pbStatus {
    border:none; border-bottom:3px solid transparent; border-radius:0;
    color:#607084; font-size:16px; font-weight:600; background:white
}
QPushButton#pbMonitoring:checked, QPushButton#pbLighting:checked,
QPushButton#pbDiagnostics:checked, QPushButton#pbStatus:checked {
    color:#b65720; border-bottom:3px solid #d67537
}
QPushButton#apply, QPushButton:checked, QPushButton#mode, QPushButton#pbPause {
    color:#be581c; background:#fff4eb; border-color:#f6bc93
}
QPushButton#plain, QPushButton#pbPower {
    padding:0 4px; border:none; background:transparent; color:#526278
}
QPushButton#plain:hover, QPushButton#pbPower:hover {color:#d67537}
QPushButton#pbPlus, QPushButton#pbMinus {
    font-size:17px; padding:0; color:#54667d
}
QPushButton#pbPlus {border-left:none; border-top-left-radius:0;
    border-bottom-left-radius:0}
QPushButton#pbMinus {border-right:none; border-top-right-radius:0;
    border-bottom-right-radius:0}
QSpinBox#sbLevel {border-radius:0; border-left:none; border-right:none;
    padding:0; font-size:14px}
QPushButton:disabled, QSpinBox:disabled, QComboBox:disabled {color:#99a5b5}
QPushButton#primary:disabled {background:#e2b296; border-color:#e2b296}
QSlider::groove:horizontal {height:6px; border-radius:3px; background:#e7ebef}
QSlider::sub-page:horizontal {background:#e98e52; border-radius:3px}
QSlider::handle:horizontal {background:white; border:2px solid #d67537;
    width:13px; margin:-5px 0; border-radius:8px}
QTextEdit {background:white; border:none; font-size:13px}
QToolTip {color:#252c36; background:white; border:1px solid #d1dbe6}
)");
}

#endif
