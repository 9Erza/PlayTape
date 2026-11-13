#pragma once

#include <QString>

namespace playtape::frontend {

inline QString get_workspace_stylesheet()
{
	return QString::fromUtf8(R"QSS(
/* === PlayTape Premium Gaming Design System (M4-D) === */

QWidget#PlayTapeWorkspace {
    background-color: #0b0d13;
    color: #f8fafc;
    font-family: "Segoe UI", "Segoe UI Variable Display", system-ui, -apple-system, sans-serif;
    font-size: 13px;
}

/* Header Bar */
QFrame#PlayTapeHeader {
    background-color: #11131b;
    border-bottom: 1px solid #1e2230;
    min-height: 56px;
    max-height: 56px;
    padding: 0 16px;
}

QLabel#PlayTapeLogo {
    font-size: 18px;
    font-weight: 800;
    letter-spacing: 2px;
    color: #ffffff;
}

QLabel#PlayTapeLogoAccent {
    font-size: 20px;
    font-weight: 900;
    color: #6366f1;
}

/* Navigation Rail (Left Sidebar) */
QFrame#PlayTapeNavRail {
    background-color: #0e1017;
    border-right: 1px solid #1e2230;
    min-width: 190px;
    max-width: 190px;
    padding: 14px 10px;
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
    margin: 3px 0;
}

QPushButton.PlayTapeNavBtn:hover {
    background-color: #181b26;
    color: #f8fafc;
}

QPushButton.PlayTapeNavBtn:checked {
    background-color: #1a1e2e;
    color: #ffffff;
    border-left: 3px solid #6366f1;
}

QPushButton.PlayTapeNavBottomBtn {
    background-color: #141722;
    border: 1px solid #24293a;
    border-radius: 6px;
    color: #94a3b8;
    font-size: 11px;
    font-weight: 600;
    padding: 8px 10px;
}

QPushButton.PlayTapeNavBottomBtn:hover {
    background-color: #1e2232;
    color: #ffffff;
    border-color: #3b4460;
}

/* Central View Area */
QStackedWidget#PlayTapeViewStack {
    background-color: #0b0d13;
}

/* Cards & Surfaces */
QFrame.PlayTapeCard {
    background-color: #131620;
    border: 1px solid #202434;
    border-radius: 10px;
    padding: 16px;
}

QFrame.PlayTapeCard:hover {
    border-color: #2b3248;
}

QFrame.PlayTapeHeroCard {
    background-color: #161926;
    border: 1px solid #283046;
    border-radius: 12px;
    padding: 20px;
}

/* Status Pills & Badges */
QLabel.PlayTapePill {
    background-color: #161a26;
    border: 1px solid #283046;
    border-radius: 14px;
    padding: 4px 12px;
    font-size: 11px;
    font-weight: 600;
    color: #cbd5e1;
}

QLabel.PlayTapePillGreen {
    background-color: rgba(16, 185, 129, 0.15);
    border: 1px solid #10b981;
    color: #34d399;
}

QLabel.PlayTapePillAmber {
    background-color: rgba(245, 158, 11, 0.15);
    border: 1px solid #f59e0b;
    color: #fbbf24;
}

QLabel.PlayTapePillRed {
    background-color: rgba(239, 68, 68, 0.15);
    border: 1px solid #ef4444;
    color: #f87171;
}

QLabel.PlayTapePillIndigo {
    background-color: rgba(99, 102, 241, 0.15);
    border: 1px solid #6366f1;
    color: #a5b4fc;
}

/* Buttons */
QPushButton.PlayTapePrimaryBtn {
    background-color: #6366f1;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    font-size: 12px;
    font-weight: 700;
    padding: 7px 16px;
}

QPushButton.PlayTapePrimaryBtn:hover {
    background-color: #4f46e5;
}

QPushButton.PlayTapePrimaryBtn:pressed {
    background-color: #4338ca;
}

QPushButton.PlayTapePrimaryBtn:disabled {
    background-color: #151822;
    border: 1px solid #202434;
    color: #475569;
}

QPushButton.PlayTapeSuccessBtn {
    background-color: #10b981;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    font-size: 12px;
    font-weight: 700;
    padding: 7px 16px;
}

QPushButton.PlayTapeSuccessBtn:hover {
    background-color: #059669;
}

QPushButton.PlayTapeSuccessBtn:disabled {
    background-color: #151822;
    border: 1px solid #202434;
    color: #475569;
}

QPushButton.PlayTapeSecondaryBtn {
    background-color: #1b1e2b;
    border: 1px solid #293044;
    border-radius: 6px;
    color: #e2e8f0;
    font-size: 12px;
    font-weight: 600;
    padding: 6px 12px;
}

QPushButton.PlayTapeSecondaryBtn:hover {
    background-color: #24293a;
    border-color: #3b4560;
    color: #ffffff;
}

QPushButton.PlayTapeSecondaryBtn:checked {
    background-color: #6366f1;
    color: #ffffff;
    border-color: #6366f1;
}

QPushButton.PlayTapeSecondaryBtn:disabled {
    background-color: #141620;
    border: 1px solid #202434;
    color: #475569;
}

QPushButton.PlayTapeDangerBtn {
    background-color: rgba(239, 68, 68, 0.15);
    border: 1px solid #dc2626;
    border-radius: 6px;
    color: #fca5a5;
    font-size: 12px;
    font-weight: 600;
    padding: 6px 12px;
}

QPushButton.PlayTapeDangerBtn:hover {
    background-color: #dc2626;
    color: #ffffff;
}

QPushButton.PlayTapeDangerBtn:disabled {
    background-color: #141620;
    border: 1px solid #202434;
    color: #475569;
}

/* Studio Canvas Container */
QFrame#StudioCanvasFrame {
    background-color: #08090d;
    border: 1px solid #1a1e2b;
    border-radius: 8px;
}

/* Studio Sidebar */
QFrame#StudioSidebar {
    background-color: #11131b;
    border-left: 1px solid #1e2230;
    min-width: 330px;
    padding: 12px;
}

/* Lists and Trees */
QListWidget.PlayTapeList {
    background-color: #131620;
    border: 1px solid #202434;
    border-radius: 6px;
    color: #f1f5f9;
    padding: 4px;
}

QListWidget.PlayTapeList::item {
    padding: 8px 10px;
    border-radius: 6px;
    margin: 1px 0;
}

QListWidget.PlayTapeList::item:hover {
    background-color: #1c202d;
}

QListWidget.PlayTapeList::item:selected {
    background-color: #24293d;
    color: #ffffff;
    border-left: 3px solid #6366f1;
}

/* ScrollBars */
QScrollBar:vertical {
    background: #0b0d13;
    width: 8px;
    margin: 0;
}

QScrollBar::handle:vertical {
    background: #232736;
    min-height: 24px;
    border-radius: 4px;
}

QScrollBar::handle:vertical:hover {
    background: #373e54;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}

QScrollBar:horizontal {
    background: #0b0d13;
    height: 8px;
    margin: 0;
}

QScrollBar::handle:horizontal {
    background: #232736;
    min-width: 24px;
    border-radius: 4px;
}

QScrollBar::handle:horizontal:hover {
    background: #373e54;
}

QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}

/* Form Controls */
QComboBox {
    background-color: #141722;
    border: 1px solid #262c3e;
    border-radius: 6px;
    color: #f1f5f9;
    padding: 6px 12px;
    min-height: 20px;
}

QComboBox:hover {
    border-color: #3e4764;
}

QComboBox::drop-down {
    border: none;
    width: 20px;
}

QSpinBox, QLineEdit {
    background-color: #141722;
    border: 1px solid #262c3e;
    border-radius: 6px;
    color: #f1f5f9;
    padding: 6px 10px;
    min-height: 20px;
}

QSpinBox:focus, QLineEdit:focus {
    border-color: #6366f1;
}

QSlider::groove:horizontal {
    height: 6px;
    background: #202434;
    border-radius: 3px;
}

QSlider::sub-page:horizontal {
    background: #6366f1;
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
    background: #818cf8;
}

QCheckBox {
    color: #e2e8f0;
    spacing: 8px;
}

QCheckBox::indicator {
    width: 18px;
    height: 18px;
    background-color: #141722;
    border: 1px solid #262c3e;
    border-radius: 4px;
}

QCheckBox::indicator:checked {
    background-color: #6366f1;
    border-color: #6366f1;
}
)QSS");
}

} // namespace playtape::frontend
