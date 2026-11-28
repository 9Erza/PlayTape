#pragma once

#include <QString>

namespace playtape::frontend {

inline QString get_workspace_stylesheet()
{
	return QString::fromUtf8(R"QSS(
/* =========================================================================
   PlayTape Premium Gaming Design System 2026 (M4-F.1 Rescue)
   ========================================================================= */

/* Root Workspace Canvas */
QWidget#PlayTapeWorkspace {
    background-color: #0B0E14;
    color: #F5F6FC;
    font-family: "Segoe UI Variable Display", "Segoe UI Variable Text", "Segoe UI", system-ui, -apple-system, sans-serif;
    font-size: 13px;
}

/* -------------------------------------------------------------------------
   Top Header Bar (Streamlined, Low Profile - 50px)
   ------------------------------------------------------------------------- */
QFrame#PlayTapeHeader {
    background-color: #10141D;
    border-bottom: 1px solid #303847;
    min-height: 50px;
    max-height: 50px;
    padding: 0 16px;
}

QLabel#PlayTapeLogo {
    font-size: 18px;
    font-weight: 900;
    letter-spacing: 1.5px;
    color: #F5F6FC;
}

QLabel#PlayTapeLogoAccent {
    font-size: 22px;
    font-weight: 900;
    color: #8B7BFF;
}

/* -------------------------------------------------------------------------
   Navigation Rail (Left Sidebar - 210px)
   ------------------------------------------------------------------------- */
QFrame#PlayTapeNavRail {
    background-color: #11131A;
    border-right: 1px solid #252832;
    min-width: 210px;
    max-width: 210px;
    padding: 16px 8px;
}

QPushButton.PlayTapeNavBtn {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    color: #B9C2D1;
    font-size: 13px;
    font-weight: 600;
    text-align: left;
    padding: 10px 14px;
    margin: 3px 0;
}

QPushButton.PlayTapeNavBtn:hover {
    background-color: #1D2431;
    color: #F5F6FC;
}

QPushButton.PlayTapeNavBtn:checked {
    background-color: #242138;
    color: #E6DEFF;
    font-weight: 700;
}

QPushButton#PlayTapeProjectLinksButton {
    background-color: #191C24;
    border: 1px solid #2A2D37;
    border-radius: 8px;
    color: #BFC1D0;
    font-size: 12px;
    font-weight: 600;
    text-align: left;
    padding: 8px 28px 8px 12px;
}

QPushButton#PlayTapeProjectLinksButton:hover, QPushButton#PlayTapeProjectLinksButton:open {
    background-color: #242138;
    color: #F5F2FF;
}

QPushButton#PlayTapeProjectLinksButton:focus {
    border-color: #A998FF;
}

QPushButton#PlayTapeProjectLinksButton::menu-indicator {
    subcontrol-origin: padding;
    subcontrol-position: right center;
}

QMenu#PlayTapeProjectLinksMenu {
    background-color: #1A1C25;
    border: 1px solid #373543;
    padding: 6px;
}

QMenu#PlayTapeProjectLinksMenu::item {
    color: #ECEAF4;
    padding: 8px 20px 8px 12px;
    border-radius: 5px;
}

QMenu#PlayTapeProjectLinksMenu::item:selected {
    background-color: #322B49;
}

QMenu#PlayTapeProjectLinksMenu::separator {
    height: 1px;
    background-color: #343540;
    margin: 5px 8px;
}

QPushButton.PlayTapeNavBottomBtn {
    background-color: #161B26;
    border: 1px solid #303847;
    border-radius: 8px;
    color: #8995A9;
    font-size: 11px;
    font-weight: 600;
    padding: 8px 12px;
}

QPushButton.PlayTapeNavBottomBtn:hover {
    background-color: #252D3C;
    color: #F5F6FC;
    border-color: #455166;
}

/* -------------------------------------------------------------------------
   Central View Area & Containers
   ------------------------------------------------------------------------- */
QStackedWidget#PlayTapeViewStack {
    background-color: #0B0E14;
}

QWidget#PlayTapeGamesView {
    background-color: #0F1016;
}

QFrame#PlayTapeCaptureOverview {
    background-color: qlineargradient(x1: 0, y1: 0, x2: 1, y2: 1,
        stop: 0 #251D3A, stop: 0.68 #191B25, stop: 1 #161923);
    border: 1px solid #373048;
    border-radius: 12px;
}

QLabel#PlayTapeCaptureMode {
    color: #BEAEFF;
    font-size: 12px;
    font-weight: 600;
}

QLabel#PlayTapeCaptureTitle {
    color: #F5F2FF;
    font-size: 30px;
    font-weight: 700;
}

QLabel#PlayTapeCaptureHint {
    color: #BEC0D1;
    font-size: 13px;
}

QLabel#PlayTapeCaptureHardware {
    color: #BEAEFF;
    font-size: 11px;
    font-weight: 600;
}

/* Cards & Surfaces */
QFrame.PlayTapeCard {
    background-color: #161B26;
    border: 1px solid #303847;
    border-radius: 14px;
    padding: 18px;
}

QFrame.PlayTapeCard:hover {
    border-color: #455166;
}

QFrame.PlayTapeHeroCard {
    background-color: #161B26;
    border: 1px solid #303847;
    border-radius: 16px;
    padding: 24px;
}

/* -------------------------------------------------------------------------
   Status Pills & Badges
   ------------------------------------------------------------------------- */
QLabel.PlayTapePill {
    background-color: #161B26;
    border: 1px solid #303847;
    border-radius: 14px;
    padding: 4px 14px;
    font-size: 11px;
    font-weight: 600;
    color: #B9C2D1;
}

QLabel.PlayTapePillGreen {
    background-color: rgba(53, 213, 161, 0.12);
    border: 1px solid #35D5A1;
    color: #35D5A1;
}

QLabel.PlayTapePillAmber {
    background-color: rgba(240, 184, 97, 0.12);
    border: 1px solid #F0B861;
    color: #F0B861;
}

QLabel.PlayTapePillRed {
    background-color: rgba(240, 108, 125, 0.12);
    border: 1px solid #F06C7D;
    color: #F06C7D;
}

QLabel.PlayTapePillIndigo {
    background-color: rgba(139, 123, 255, 0.15);
    border: 1px solid #8B7BFF;
    color: #C3BBFF;
}

/* Hotkey Badge */
QLabel.PlayTapeHotkeyBadge {
    background-color: #1D2431;
    border: 1px solid #303847;
    border-radius: 6px;
    padding: 3px 8px;
    font-size: 11px;
    font-weight: 700;
    color: #8B7BFF;
}

/* -------------------------------------------------------------------------
   Buttons (Primary Iris, Secondary Charcoal, Danger Crimson, Success)
   ------------------------------------------------------------------------- */
QPushButton.PlayTapePrimaryBtn {
    background-color: #8B7BFF;
    color: #FFFFFF;
    border: none;
    border-radius: 8px;
    font-size: 13px;
    font-weight: 700;
    padding: 8px 18px;
}

QPushButton.PlayTapePrimaryBtn:hover {
    background-color: #A095FF;
}

QPushButton.PlayTapePrimaryBtn:pressed {
    background-color: #7164DC;
}

QPushButton.PlayTapePrimaryBtn:disabled {
    background-color: #161B26;
    border: 1px solid #303847;
    color: #455166;
}

QPushButton.PlayTapeSecondaryBtn {
    background-color: #252D3C;
    border: 1px solid #303847;
    border-radius: 8px;
    color: #F5F6FC;
    font-size: 12px;
    font-weight: 600;
    padding: 7px 14px;
}

QPushButton.PlayTapeSecondaryBtn:hover {
    background-color: #303847;
    border-color: #455166;
    color: #FFFFFF;
}

QPushButton.PlayTapeSecondaryBtn:pressed {
    background-color: #1D2431;
}

QPushButton.PlayTapeSecondaryBtn:checked {
    background-color: #8B7BFF;
    color: #FFFFFF;
    border-color: #8B7BFF;
}

QPushButton.PlayTapeSecondaryBtn:disabled {
    background-color: #10141D;
    border: 1px solid #252D3C;
    color: #455166;
}

QPushButton.PlayTapeDangerBtn {
    background-color: rgba(240, 108, 125, 0.12);
    border: 1px solid #F06C7D;
    border-radius: 8px;
    color: #FFA5B0;
    font-size: 12px;
    font-weight: 600;
    padding: 7px 14px;
}

QPushButton.PlayTapeDangerBtn:hover {
    background-color: #F06C7D;
    color: #FFFFFF;
}

QPushButton.PlayTapeDangerBtn:disabled {
    background-color: #10141D;
    border: 1px solid #252D3C;
    color: #455166;
}

QPushButton.PlayTapeSuccessBtn {
    background-color: #35D5A1;
    color: #0B0E14;
    border: none;
    border-radius: 8px;
    font-size: 12px;
    font-weight: 700;
    padding: 8px 18px;
}

QPushButton.PlayTapeSuccessBtn:hover {
    background-color: #4CE2AF;
}

QPushButton.PlayTapeSuccessBtn:disabled {
    background-color: #161B26;
    border: 1px solid #303847;
    color: #455166;
}

/* -------------------------------------------------------------------------
   Studio Canvas & Sidebar
   ------------------------------------------------------------------------- */
QFrame#StudioCanvasFrame {
    background-color: #07090E;
    border: 1px solid #303847;
    border-radius: 12px;
}

QFrame#StudioSidebar {
    background-color: #10141D;
    border-left: 1px solid #303847;
    min-width: 340px;
    padding: 14px;
}

/* -------------------------------------------------------------------------
   Lists and Trees
   ------------------------------------------------------------------------- */
QListWidget.PlayTapeList {
    background-color: #161B26;
    border: 1px solid #303847;
    border-radius: 10px;
    color: #F5F6FC;
    padding: 6px;
}

QListWidget.PlayTapeList::item {
    padding: 10px 14px;
    border-radius: 6px;
    margin: 2px 0;
}

QListWidget.PlayTapeList::item:hover {
    background-color: #252D3C;
}

QListWidget.PlayTapeList::item:selected {
    background-color: #252D3C;
    color: #FFFFFF;
    border-left: 4px solid #8B7BFF;
}

/* -------------------------------------------------------------------------
   ScrollBars (Sleek 6px)
   ------------------------------------------------------------------------- */
QScrollBar:vertical {
    background: transparent;
    width: 6px;
    margin: 0;
}

QScrollBar::handle:vertical {
    background: #303847;
    min-height: 24px;
    border-radius: 3px;
}

QScrollBar::handle:vertical:hover {
    background: #455166;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0px;
}

QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
    background: none;
}

QScrollBar:horizontal {
    background: transparent;
    height: 6px;
    margin: 0;
}

QScrollBar::handle:horizontal {
    background: #303847;
    min-width: 24px;
    border-radius: 3px;
}

QScrollBar::handle:horizontal:hover {
    background: #455166;
}

QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    width: 0px;
}

QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {
    background: none;
}

/* -------------------------------------------------------------------------
   Form Controls (Inputs, Combos, Sliders, Checkboxes)
   ------------------------------------------------------------------------- */
QComboBox {
    background-color: #1D2431;
    border: 1px solid #303847;
    border-radius: 8px;
    color: #F5F6FC;
    padding: 7px 12px;
    min-height: 22px;
}

QComboBox:hover {
    border-color: #455166;
}

QComboBox:focus {
    border-color: #8B7BFF;
}

QComboBox::drop-down {
    border: none;
    width: 22px;
}

QComboBox QAbstractItemView {
    background-color: #1D2431;
    border: 1px solid #303847;
    border-radius: 8px;
    selection-background-color: #252D3C;
    selection-color: #FFFFFF;
    color: #F5F6FC;
    outline: none;
    padding: 4px;
}

QSpinBox, QLineEdit {
    background-color: #1D2431;
    border: 1px solid #303847;
    border-radius: 8px;
    color: #F5F6FC;
    padding: 7px 10px;
    min-height: 22px;
}

QSpinBox:focus, QLineEdit:focus {
    border-color: #8B7BFF;
}

QSlider::groove:horizontal {
    height: 4px;
    background: #303847;
    border-radius: 2px;
}

QSlider::sub-page:horizontal {
    background: #8B7BFF;
    border-radius: 2px;
}

QSlider::handle:horizontal {
    background: #FFFFFF;
    width: 14px;
    margin-top: -5px;
    margin-bottom: -5px;
    border-radius: 7px;
}

QSlider::handle:horizontal:hover {
    background: #A095FF;
}

QCheckBox {
    color: #B9C2D1;
    spacing: 8px;
}

QCheckBox::indicator {
    width: 18px;
    height: 18px;
    background-color: #1D2431;
    border: 1px solid #303847;
    border-radius: 5px;
}

QCheckBox::indicator:hover {
    border-color: #8B7BFF;
}

QCheckBox::indicator:checked {
    background-color: #8B7BFF;
    border-color: #8B7BFF;
}

/* -------------------------------------------------------------------------
   Popups, Menus & Tooltips
   ------------------------------------------------------------------------- */
QToolTip {
    background-color: #1D2431;
    color: #F5F6FC;
    border: 1px solid #303847;
    border-radius: 6px;
    padding: 6px 10px;
    font-size: 11px;
}

QMenu {
    background-color: #1D2431;
    border: 1px solid #303847;
    border-radius: 10px;
    padding: 6px;
    color: #F5F6FC;
}

QMenu::item {
    padding: 8px 18px;
    border-radius: 6px;
    font-size: 12px;
}

QMenu::item:selected {
    background-color: #252D3C;
    color: #FFFFFF;
}

QMenu::separator {
    height: 1px;
    background-color: #303847;
    margin: 4px 8px;
}

/* -------------------------------------------------------------------------
   Splitter Handles
   ------------------------------------------------------------------------- */
QSplitter::handle:horizontal {
    background-color: #303847;
}

QSplitter::handle:horizontal:hover {
    background-color: #8B7BFF;
}
)QSS");
}

} // namespace playtape::frontend
