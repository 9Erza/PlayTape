#pragma once

#include <QString>

namespace playtape::frontend {

inline QString get_workspace_stylesheet()
{
	return QString::fromUtf8(R"QSS(
/* === PlayTape Workspace Dark Gaming Aesthetic === */

QWidget#PlayTapeWorkspace {
    background-color: #0f1115;
    color: #f1f5f9;
    font-family: "Segoe UI Variable Display", "Segoe UI", system-ui, sans-serif;
    font-size: 13px;
}

/* Header Bar */
QFrame#PlayTapeHeader {
    background-color: #13161c;
    border-bottom: 1px solid #232834;
    min-height: 54px;
    max-height: 54px;
    padding: 0 16px;
}

QLabel#PlayTapeLogo {
    font-size: 17px;
    font-weight: 800;
    letter-spacing: 2px;
    color: #ffffff;
}

QLabel#PlayTapeLogoAccent {
    font-size: 20px;
    font-weight: 900;
    color: #00d2c4;
}

/* Navigation Rail (Left Sidebar) */
QFrame#PlayTapeNavRail {
    background-color: #12141a;
    border-right: 1px solid #232834;
    min-width: 180px;
    max-width: 180px;
    padding: 12px 8px;
}

QPushButton.PlayTapeNavBtn {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    color: #94a3b8;
    font-size: 13px;
    font-weight: 600;
    text-align: left;
    padding: 10px 14px;
    margin: 2px 0;
}

QPushButton.PlayTapeNavBtn:hover {
    background-color: #1c202a;
    color: #f8fafc;
}

QPushButton.PlayTapeNavBtn:checked {
    background-color: #192b33;
    color: #00d2c4;
    border-left: 3px solid #00d2c4;
}

QPushButton.PlayTapeNavBottomBtn {
    background-color: #181c24;
    border: 1px solid #282f3e;
    border-radius: 6px;
    color: #94a3b8;
    font-size: 11px;
    font-weight: 600;
    padding: 8px 10px;
}

QPushButton.PlayTapeNavBottomBtn:hover {
    background-color: #222733;
    color: #ffffff;
    border-color: #3b455b;
}

/* Central View Area */
QStackedWidget#PlayTapeViewStack {
    background-color: #0f1115;
}

/* Generic Cards */
QFrame.PlayTapeCard {
    background-color: #161920;
    border: 1px solid #232834;
    border-radius: 10px;
    padding: 16px;
}

QFrame.PlayTapeCard:hover {
    border-color: #2c3342;
}

/* Status Pills */
QLabel.PlayTapePill {
    background-color: #1a1e28;
    border: 1px solid #282f3e;
    border-radius: 14px;
    padding: 4px 12px;
    font-size: 11px;
    font-weight: 600;
    color: #cbd5e1;
}

QLabel.PlayTapePillGreen {
    background-color: rgba(34, 197, 94, 0.15);
    border: 1px solid #22c55e;
    color: #4ade80;
}

QLabel.PlayTapePillAmber {
    background-color: rgba(234, 179, 8, 0.15);
    border: 1px solid #eab308;
    color: #facc15;
}

QLabel.PlayTapePillRed {
    background-color: rgba(239, 68, 68, 0.15);
    border: 1px solid #ef4444;
    color: #f87171;
}

/* Buttons */
QPushButton.PlayTapePrimaryBtn {
    background-color: #00d2c4;
    color: #081318;
    border: none;
    border-radius: 6px;
    font-size: 12px;
    font-weight: 700;
    padding: 7px 16px;
}

QPushButton.PlayTapePrimaryBtn:hover {
    background-color: #00ebd9;
}

QPushButton.PlayTapePrimaryBtn:pressed {
    background-color: #00b3a6;
}

QPushButton.PlayTapePrimaryBtn:disabled {
    background-color: #1a1e26;
    border: 1px solid #282f3e;
    color: #4b5563;
}

QPushButton.PlayTapeSecondaryBtn {
    background-color: #1e232e;
    border: 1px solid #2c3343;
    border-radius: 6px;
    color: #e2e8f0;
    font-size: 12px;
    font-weight: 600;
    padding: 6px 10px;
}

QPushButton.PlayTapeSecondaryBtn:hover {
    background-color: #272d3b;
    border-color: #3f495e;
    color: #ffffff;
}

QPushButton.PlayTapeSecondaryBtn:checked {
    background-color: #00d2c4;
    color: #081318;
    border-color: #00d2c4;
}

QPushButton.PlayTapeSecondaryBtn:disabled {
    background-color: #161920;
    border: 1px solid #232834;
    color: #4b5563;
}

QPushButton.PlayTapeDangerBtn {
    background-color: rgba(239, 68, 68, 0.15);
    border: 1px solid #ef4444;
    border-radius: 6px;
    color: #f87171;
    font-size: 12px;
    font-weight: 600;
    padding: 7px 12px;
}

QPushButton.PlayTapeDangerBtn:hover {
    background-color: #ef4444;
    color: #ffffff;
}

QPushButton.PlayTapeDangerBtn:disabled {
    background-color: #161920;
    border: 1px solid #232834;
    color: #4b5563;
}

/* Studio Canvas Container */
QFrame#StudioCanvasFrame {
    background-color: #090a0d;
    border: 1px solid #20242f;
    border-radius: 8px;
}

/* Studio Sidebar */
QFrame#StudioSidebar {
    background-color: #13161c;
    border-left: 1px solid #232834;
    min-width: 280px;
    max-width: 320px;
    padding: 12px;
}

/* Lists and Trees */
QListWidget.PlayTapeList {
    background-color: #161920;
    border: 1px solid #232834;
    border-radius: 6px;
    color: #f1f5f9;
    padding: 4px;
}

QListWidget.PlayTapeList::item {
    padding: 7px 10px;
    border-radius: 4px;
    margin: 1px 0;
}

QListWidget.PlayTapeList::item:hover {
    background-color: #1e232e;
}

QListWidget.PlayTapeList::item:selected {
    background-color: #1f363d;
    color: #00d2c4;
    border-left: 2px solid #00d2c4;
}

/* ScrollBars */
QScrollBar:vertical {
    background: #0f1115;
    width: 8px;
    margin: 0;
}

QScrollBar::handle:vertical {
    background: #252a36;
    min-height: 24px;
    border-radius: 4px;
}

QScrollBar::handle:vertical:hover {
    background: #3b4255;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}

QScrollBar:horizontal {
    background: #0f1115;
    height: 8px;
    margin: 0;
}

QScrollBar::handle:horizontal {
    background: #252a36;
    min-width: 24px;
    border-radius: 4px;
}

QScrollBar::handle:horizontal:hover {
    background: #3b4255;
}

QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}

/* Form Controls */
QComboBox {
    background-color: #181c24;
    border: 1px solid #2a3141;
    border-radius: 6px;
    color: #f1f5f9;
    padding: 6px 12px;
}

QComboBox:hover {
    border-color: #3e485e;
}

QComboBox::drop-down {
    border: none;
    width: 20px;
}

QSpinBox, QLineEdit {
    background-color: #181c24;
    border: 1px solid #2a3141;
    border-radius: 6px;
    color: #f1f5f9;
    padding: 6px 10px;
}

QSpinBox:focus, QLineEdit:focus {
    border-color: #00d2c4;
}

QSlider::groove:horizontal {
    height: 6px;
    background: #252a36;
    border-radius: 3px;
}

QSlider::sub-page:horizontal {
    background: #00d2c4;
    border-radius: 3px;
}

QSlider::handle:horizontal {
    background: #ffffff;
    width: 16px;
    margin-top: -5px;
    margin-bottom: -5px;
    border-radius: 8px;
}

QSlider::handle:horizontal:hover {
    background: #00ebd9;
}

QCheckBox {
    color: #e2e8f0;
    spacing: 8px;
}

QCheckBox::indicator {
    width: 18px;
    height: 18px;
    background-color: #181c24;
    border: 1px solid #2a3141;
    border-radius: 4px;
}

QCheckBox::indicator:checked {
    background-color: #00d2c4;
    border-color: #00d2c4;
}
)QSS");
}

} // namespace playtape::frontend
