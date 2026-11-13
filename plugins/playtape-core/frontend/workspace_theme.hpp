#pragma once

#include <QString>

namespace playtape::frontend {

inline QString get_workspace_stylesheet()
{
	return QString::fromUtf8(R"QSS(
/* =========================================================================
   PlayTape Premium Gaming Design System 2026 (M4-F)
   ========================================================================= */

/* Root Workspace Canvas */
QWidget#PlayTapeWorkspace {
    background-color: #0D1017;
    color: #F3F5FC;
    font-family: "Segoe UI Variable Display", "Segoe UI Variable Text", "Segoe UI", system-ui, -apple-system, sans-serif;
    font-size: 13px;
}

/* -------------------------------------------------------------------------
   Top Header Bar (Streamlined, Low Profile)
   ------------------------------------------------------------------------- */
QFrame#PlayTapeHeader {
    background-color: #131722;
    border-bottom: 1px solid #232A38;
    min-height: 50px;
    max-height: 50px;
    padding: 0 16px;
}

QLabel#PlayTapeLogo {
    font-size: 17px;
    font-weight: 800;
    letter-spacing: 1.5px;
    color: #F3F5FC;
}

QLabel#PlayTapeLogoAccent {
    font-size: 22px;
    font-weight: 900;
    color: #8178FF;
}

/* -------------------------------------------------------------------------
   Navigation Rail (Left Sidebar)
   ------------------------------------------------------------------------- */
QFrame#PlayTapeNavRail {
    background-color: #10141D;
    border-right: 1px solid #232A38;
    min-width: 210px;
    max-width: 210px;
    padding: 16px 10px;
}

QPushButton.PlayTapeNavBtn {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    color: #B0BACC;
    font-size: 13px;
    font-weight: 600;
    text-align: left;
    padding: 10px 14px;
    margin: 3px 0;
}

QPushButton.PlayTapeNavBtn:hover {
    background-color: #1D2431;
    color: #F3F5FC;
}

QPushButton.PlayTapeNavBtn:checked {
    background-color: #1D2431;
    color: #FFFFFF;
    border-left: 4px solid #8178FF;
}

QPushButton.PlayTapeNavBottomBtn {
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 8px;
    color: #8390A5;
    font-size: 11px;
    font-weight: 600;
    padding: 8px 12px;
}

QPushButton.PlayTapeNavBottomBtn:hover {
    background-color: #232B3A;
    color: #F3F5FC;
    border-color: #3B485E;
}

/* -------------------------------------------------------------------------
   Central View Area & Containers
   ------------------------------------------------------------------------- */
QStackedWidget#PlayTapeViewStack {
    background-color: #0D1017;
}

/* Cards & Surfaces */
QFrame.PlayTapeCard {
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 12px;
    padding: 16px;
}

QFrame.PlayTapeCard:hover {
    border-color: #3B485E;
}

QFrame.PlayTapeHeroCard {
    background-color: #1A202C;
    border: 1px solid #303B4C;
    border-radius: 14px;
    padding: 24px;
}

/* -------------------------------------------------------------------------
   Status Pills & Badges
   ------------------------------------------------------------------------- */
QLabel.PlayTapePill {
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 12px;
    padding: 4px 12px;
    font-size: 11px;
    font-weight: 600;
    color: #B0BACC;
}

QLabel.PlayTapePillGreen {
    background-color: rgba(56, 214, 162, 0.12);
    border: 1px solid #38D6A2;
    color: #38D6A2;
}

QLabel.PlayTapePillAmber {
    background-color: rgba(240, 190, 98, 0.12);
    border: 1px solid #F0BE62;
    color: #F0BE62;
}

QLabel.PlayTapePillRed {
    background-color: rgba(241, 107, 122, 0.12);
    border: 1px solid #F16B7A;
    color: #F16B7A;
}

QLabel.PlayTapePillIndigo {
    background-color: rgba(129, 120, 255, 0.15);
    border: 1px solid #8178FF;
    color: #A5B4FC;
}

/* Hotkey Badge */
QLabel.PlayTapeHotkeyBadge {
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 6px;
    padding: 3px 8px;
    font-size: 11px;
    font-weight: 700;
    color: #8178FF;
}

/* -------------------------------------------------------------------------
   Buttons (Primary Iris, Secondary Charcoal, Danger Crimson, Success)
   ------------------------------------------------------------------------- */
QPushButton.PlayTapePrimaryBtn {
    background-color: #8178FF;
    color: #FFFFFF;
    border: none;
    border-radius: 8px;
    font-size: 12px;
    font-weight: 700;
    padding: 8px 18px;
}

QPushButton.PlayTapePrimaryBtn:hover {
    background-color: #9690FF;
}

QPushButton.PlayTapePrimaryBtn:pressed {
    background-color: #6860DC;
}

QPushButton.PlayTapePrimaryBtn:disabled {
    background-color: #171C27;
    border: 1px solid #2B3545;
    color: #475569;
}

QPushButton.PlayTapeSecondaryBtn {
    background-color: #1D2431;
    border: 1px solid #2B3545;
    border-radius: 8px;
    color: #E2E8F0;
    font-size: 12px;
    font-weight: 600;
    padding: 7px 14px;
}

QPushButton.PlayTapeSecondaryBtn:hover {
    background-color: #283244;
    border-color: #3B485E;
    color: #FFFFFF;
}

QPushButton.PlayTapeSecondaryBtn:checked {
    background-color: #8178FF;
    color: #FFFFFF;
    border-color: #8178FF;
}

QPushButton.PlayTapeSecondaryBtn:disabled {
    background-color: #131722;
    border: 1px solid #202634;
    color: #475569;
}

QPushButton.PlayTapeDangerBtn {
    background-color: rgba(241, 107, 122, 0.12);
    border: 1px solid #F16B7A;
    border-radius: 8px;
    color: #FCA5A5;
    font-size: 12px;
    font-weight: 600;
    padding: 7px 14px;
}

QPushButton.PlayTapeDangerBtn:hover {
    background-color: #F16B7A;
    color: #FFFFFF;
}

QPushButton.PlayTapeDangerBtn:disabled {
    background-color: #131722;
    border: 1px solid #202634;
    color: #475569;
}

QPushButton.PlayTapeSuccessBtn {
    background-color: #38D6A2;
    color: #0D1017;
    border: none;
    border-radius: 8px;
    font-size: 12px;
    font-weight: 700;
    padding: 8px 18px;
}

QPushButton.PlayTapeSuccessBtn:hover {
    background-color: #4EEDB7;
}

QPushButton.PlayTapeSuccessBtn:disabled {
    background-color: #171C27;
    border: 1px solid #2B3545;
    color: #475569;
}

/* -------------------------------------------------------------------------
   Studio Canvas & Sidebar
   ------------------------------------------------------------------------- */
QFrame#StudioCanvasFrame {
    background-color: #090B10;
    border: 1px solid #232A38;
    border-radius: 10px;
}

QFrame#StudioSidebar {
    background-color: #131722;
    border-left: 1px solid #232A38;
    min-width: 340px;
    padding: 12px;
}

/* -------------------------------------------------------------------------
   Lists and Trees
   ------------------------------------------------------------------------- */
QListWidget.PlayTapeList {
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 8px;
    color: #F3F5FC;
    padding: 4px;
}

QListWidget.PlayTapeList::item {
    padding: 8px 12px;
    border-radius: 6px;
    margin: 1px 0;
}

QListWidget.PlayTapeList::item:hover {
    background-color: #232B3A;
}

QListWidget.PlayTapeList::item:selected {
    background-color: #232B3A;
    color: #FFFFFF;
    border-left: 3px solid #8178FF;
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
    background: #2B3545;
    min-height: 24px;
    border-radius: 3px;
}

QScrollBar::handle:vertical:hover {
    background: #3B485E;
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
    background: #2B3545;
    min-width: 24px;
    border-radius: 3px;
}

QScrollBar::handle:horizontal:hover {
    background: #3B485E;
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
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 8px;
    color: #F3F5FC;
    padding: 6px 12px;
    min-height: 22px;
}

QComboBox:hover {
    border-color: #3B485E;
}

QComboBox:focus {
    border-color: #8178FF;
}

QComboBox::drop-down {
    border: none;
    width: 22px;
}

QComboBox QAbstractItemView {
    background-color: #1D2431;
    border: 1px solid #303B4C;
    border-radius: 8px;
    selection-background-color: #2B3545;
    selection-color: #FFFFFF;
    color: #F3F5FC;
    outline: none;
    padding: 4px;
}

QSpinBox, QLineEdit {
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 8px;
    color: #F3F5FC;
    padding: 6px 10px;
    min-height: 22px;
}

QSpinBox:focus, QLineEdit:focus {
    border-color: #8178FF;
}

QSlider::groove:horizontal {
    height: 4px;
    background: #2B3545;
    border-radius: 2px;
}

QSlider::sub-page:horizontal {
    background: #8178FF;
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
    background: #9690FF;
}

QCheckBox {
    color: #E2E8F0;
    spacing: 8px;
}

QCheckBox::indicator {
    width: 18px;
    height: 18px;
    background-color: #171C27;
    border: 1px solid #2B3545;
    border-radius: 5px;
}

QCheckBox::indicator:hover {
    border-color: #8178FF;
}

QCheckBox::indicator:checked {
    background-color: #8178FF;
    border-color: #8178FF;
}

/* -------------------------------------------------------------------------
   Popups, Menus & Tooltips
   ------------------------------------------------------------------------- */
QToolTip {
    background-color: #1D2431;
    color: #F3F5FC;
    border: 1px solid #303B4C;
    border-radius: 6px;
    padding: 6px 10px;
    font-size: 11px;
}

QMenu {
    background-color: #1D2431;
    border: 1px solid #303B4C;
    border-radius: 8px;
    padding: 4px;
    color: #F3F5FC;
}

QMenu::item {
    padding: 7px 18px;
    border-radius: 6px;
    font-size: 12px;
}

QMenu::item:selected {
    background-color: #2B3545;
    color: #FFFFFF;
}

QMenu::separator {
    height: 1px;
    background-color: #2B3545;
    margin: 4px 8px;
}

/* -------------------------------------------------------------------------
   Splitter Handles
   ------------------------------------------------------------------------- */
QSplitter::handle:horizontal {
    background-color: #232A38;
}

QSplitter::handle:horizontal:hover {
    background-color: #8178FF;
}
)QSS");
}

} // namespace playtape::frontend
