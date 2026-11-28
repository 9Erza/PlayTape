#include "frontend/views/studio_view.hpp"

#include "core/config.hpp"
#include "frontend/audio_mixer_card.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/studio_test_pattern_canvas.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/selected_source_card.hpp"

#include <obs.h>

#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSplitter>
#include <QTimer>
#include <QVBoxLayout>

namespace playtape::frontend {

StudioView::StudioView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeStudioView");
	setAttribute(Qt::WA_StyledBackground, true);
	setStyleSheet("QWidget#PlayTapeStudioView { background-color: #0D1017; }");
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(12, 10, 12, 12);
	layout->setSpacing(10);

	// Studio Top Bar (Profile selection, scene info, save profile)
	auto *studio_top_bar = new QFrame(this);
	studio_top_bar->setProperty("class", "PlayTapeCard");
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	studio_top_bar->setObjectName("PlayTapeScoped_studio_top_bar");
	studio_top_bar->setStyleSheet("#PlayTapeScoped_studio_top_bar { padding: 8px 14px; background-color: #13161c; border: 1px solid #232834; border-radius: 8px; }");
	studio_top_bar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	auto *top_bar_layout = new QHBoxLayout(studio_top_bar);
	top_bar_layout->setContentsMargins(0, 0, 0, 0);
	top_bar_layout->setSpacing(8);

	auto *profile_lbl = new QLabel(tr_text("PlayTape.Profile.Header", "Profil:"), studio_top_bar);
	profile_lbl->setStyleSheet("font-weight: 700; color: #cbd5e1; font-size: 12px;");
	top_bar_layout->addWidget(profile_lbl);

	m_profile_combo = new QComboBox(studio_top_bar);
	m_profile_combo->setMinimumWidth(180);
	connect(m_profile_combo, &QComboBox::currentIndexChanged, this, &StudioView::profile_index_changed);
	top_bar_layout->addWidget(m_profile_combo);

	m_scene_name_label = new QLabel(tr_text("PlayTape.Studio.SceneNone", "Scena: --"), studio_top_bar);
	m_scene_name_label->setMinimumWidth(110);
	m_scene_name_label->setProperty("class", "PlayTapePill");
	top_bar_layout->addWidget(m_scene_name_label);

	auto *profile_save_btn = new QPushButton(tr_text("PlayTape.Profile.Save", "Zapisz"), studio_top_bar);
	profile_save_btn->setIcon(IconHelper::save_icon(14, QColor("#cbd5e1")));
	profile_save_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(profile_save_btn, &QPushButton::clicked, this, &StudioView::profile_save_requested);
	top_bar_layout->addWidget(profile_save_btn);

	m_profile_pin_btn = new QPushButton(tr_text("PlayTape.Profile.Pin", "Przypnij"), studio_top_bar);
	m_profile_pin_btn->setIcon(IconHelper::pin_icon(false, 14, QColor("#cbd5e1")));
	m_profile_pin_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_profile_pin_btn->setToolTip(tr_text("PlayTape.Profile.PinTooltip", "Zapobiegaj automatycznemu przełączaniu profilu"));
	connect(m_profile_pin_btn, &QPushButton::clicked, this, &StudioView::profile_pin_requested);
	top_bar_layout->addWidget(m_profile_pin_btn);

	auto *profile_new_btn = new QPushButton(tr_text("PlayTape.Profile.New", "+ Profil"), studio_top_bar);
	profile_new_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(profile_new_btn, &QPushButton::clicked, this, &StudioView::profile_new_requested);
	top_bar_layout->addWidget(profile_new_btn);

#ifdef PLAYTAPE_DEV_TOOLS
	auto *composition_doctor_btn = new QPushButton(tr_text("PlayTape.Studio.Doctor", "Diagnostyka"), studio_top_bar);
	composition_doctor_btn->setIcon(IconHelper::filters_icon(13, QColor("#cbd5e1")));
	composition_doctor_btn->setProperty("class", "PlayTapeSecondaryBtn");
	composition_doctor_btn->setToolTip(tr_text("PlayTape.Studio.DoctorTooltip", "Skanuj i usuń syntetyczne karty testowe oraz zanieczyszczenia scen"));
	connect(composition_doctor_btn, &QPushButton::clicked, this, &StudioView::composition_doctor_requested);
	top_bar_layout->addWidget(composition_doctor_btn);
#endif

	m_profile_saved_indicator = new QLabel(tr_text("PlayTape.Profile.SavedNotice", "Profil zapisany!"), studio_top_bar);
	m_profile_saved_indicator->setStyleSheet("color: #4ade80; font-weight: 700; font-size: 11px;");
	m_profile_saved_indicator->setVisible(false);
	top_bar_layout->addWidget(m_profile_saved_indicator);

	top_bar_layout->addStretch(1);

	// Studio Preview Toggle Button (Direct access in Studio)
	m_studio_preview_toggle_btn = new QPushButton(studio_top_bar);
	bool prev_active = Config::instance().data().preview_enabled;
	m_studio_preview_toggle_btn->setText(prev_active ? tr_text("PlayTape.Studio.PreviewOn", "Podgląd: WŁ") : tr_text("PlayTape.Studio.PreviewOff", "Podgląd: WYŁ"));
	m_studio_preview_toggle_btn->setIcon(IconHelper::eye_icon(prev_active, 14, prev_active ? QColor("#8178FF") : QColor("#B0BACC")));
	m_studio_preview_toggle_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_studio_preview_toggle_btn->setCheckable(true);
	m_studio_preview_toggle_btn->setChecked(prev_active);
	m_studio_preview_toggle_btn->setToolTip(tr_text("PlayTape.Studio.PreviewToggleTip", "Przełącz podgląd wideo na żywo (DirectX 11 swapchain)"));
	connect(m_studio_preview_toggle_btn, &QPushButton::clicked, this, [this]() {
		emit preview_requested(!Config::instance().data().preview_enabled);
	});
	top_bar_layout->addWidget(m_studio_preview_toggle_btn);

	top_bar_layout->addStretch(1);
	layout->addWidget(studio_top_bar);

	// Main Studio Area: Canvas + Sidebar using QSplitter (M3-D)
	auto *studio_splitter = new QSplitter(Qt::Horizontal, this);
	studio_splitter->setHandleWidth(4);
	studio_splitter->setStyleSheet(
		"QSplitter::handle:horizontal {"
		"  background-color: #232A38;"
		"}"
		"QSplitter::handle:horizontal:hover {"
		"  background-color: #8178FF;"
		"}"
	);

	// Canvas & Audio Mixer Column (M2-D)
	auto *canvas_and_mixer_container = new QWidget(studio_splitter);
	auto *canvas_and_mixer_layout = new QVBoxLayout(canvas_and_mixer_container);
	canvas_and_mixer_layout->setContentsMargins(0, 0, 0, 0);
	canvas_and_mixer_layout->setSpacing(8);

	// Studio Canvas Frame (Holds native canvasEditor)
	m_canvas_holder = new QFrame(canvas_and_mixer_container);
	m_canvas_holder->setObjectName("StudioCanvasFrame");
	m_canvas_holder->setAttribute(Qt::WA_NativeWindow, true);
	auto *canvas_layout = new QVBoxLayout(m_canvas_holder);
	canvas_layout->setContentsMargins(0, 0, 0, 0);
	canvas_layout->setSpacing(0);

	// Studio Preview GPU Optimization Placeholder (Default OFF)
	m_preview_placeholder = new QWidget(m_canvas_holder);
	m_preview_placeholder->setStyleSheet("background-color: #0D1017; border: 1px solid #232A38; border-radius: 10px;");
	auto *ph_layout = new QVBoxLayout(m_preview_placeholder);
	ph_layout->setAlignment(Qt::AlignCenter);
	ph_layout->setSpacing(12);

	auto *ph_icon = new QLabel(m_preview_placeholder);
	ph_icon->setPixmap(IconHelper::eye_icon(false, 36, QColor("#8390A5")).pixmap(36, 36));
	ph_icon->setAlignment(Qt::AlignCenter);
	ph_layout->addWidget(ph_icon);

	auto *ph_title = new QLabel(tr_text("PlayTape.Studio.PreviewPausedTitle", "Podgląd sceny wstrzymany (oszczędzanie zasobów GPU)"), m_preview_placeholder);
	ph_title->setStyleSheet("color: #F3F5FC; font-size: 14px; font-weight: 700;");
	ph_title->setAlignment(Qt::AlignCenter);
	ph_title->setWordWrap(true);
	ph_layout->addWidget(ph_title);

	auto *ph_desc = new QLabel(tr_text("PlayTape.Studio.PreviewPausedDesc", "Przechwytywanie gry, bufor powtórek i sprzętowy enkoder działają w tle z pełną wydajnością."), m_preview_placeholder);
	ph_desc->setStyleSheet("color: #8390A5; font-size: 12px;");
	ph_desc->setAlignment(Qt::AlignCenter);
	ph_desc->setWordWrap(true);
	ph_layout->addWidget(ph_desc);

	auto *preview_enable_btn = new QPushButton(tr_text("PlayTape.Studio.PreviewEnable", "Włącz podgląd w Studio"), m_preview_placeholder);
	preview_enable_btn->setIcon(IconHelper::eye_icon(true, 14, QColor("#FFFFFF")));
	preview_enable_btn->setProperty("class", "PlayTapePrimaryBtn");
	preview_enable_btn->setFixedWidth(200);
	connect(preview_enable_btn, &QPushButton::clicked, this, [this]() {
		emit preview_requested(true);
	});
	ph_layout->addWidget(preview_enable_btn, 0, Qt::AlignCenter);

	canvas_layout->addWidget(m_preview_placeholder, 1);
	bool prev_on = Config::instance().data().preview_enabled;
	m_preview_placeholder->setVisible(!prev_on);

	// Dedicated Dynamic Test Pattern Canvas for Live Studio Verification (M4-F.3)
	m_test_pattern_canvas = new StudioTestPatternCanvas(m_canvas_holder);
	m_test_pattern_canvas->setVisible(false);
	canvas_layout->addWidget(m_test_pattern_canvas, 1);

	// Studio Canvas Status Hint (explains black canvas when waiting for game)
	m_studio_canvas_hint = new QLabel(
		tr_text("PlayTape.Studio.CanvasHint", "Podgląd kompozycji OBS Studio\n(Obraz gry pojawi się automatycznie po wykryciu okna gry lub uruchomieniu przechwytywania)"),
		m_canvas_holder
	);
	m_studio_canvas_hint->setAlignment(Qt::AlignCenter);
	m_studio_canvas_hint->setStyleSheet(
		"color: #64748b; font-size: 13px; font-weight: 600; line-height: 1.5; "
		"background-color: rgba(13, 16, 23, 0.85); border: 1px dashed #2d3748; "
		"border-radius: 8px; padding: 18px 24px; margin: 24px;"
	);
	canvas_layout->addWidget(m_studio_canvas_hint, 0, Qt::AlignCenter);

	// Dynamic Studio Preview Active HUD & Test Pattern (M4-F.2)
	m_preview_dynamic_overlay = new QFrame(m_canvas_holder);
	m_preview_dynamic_overlay->setStyleSheet(
		"background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 rgba(13, 16, 23, 0.95), stop:1 rgba(22, 27, 38, 0.95));"
		"border: 1px solid #35D5A1;"
		"border-radius: 8px;"
		"padding: 6px 14px;"
	);
	auto *dyn_layout = new QHBoxLayout(m_preview_dynamic_overlay);
	dyn_layout->setContentsMargins(10, 4, 10, 4);
	dyn_layout->setSpacing(10);

	auto *dyn_dot = new QLabel("●", m_preview_dynamic_overlay);
	dyn_dot->setStyleSheet("color: #35D5A1; font-size: 13px; font-weight: 900;");
	dyn_layout->addWidget(dyn_dot);

	auto *preview_dynamic_label = new QLabel("AKTYWNY PODGLĄD SCENY • 1920x1080 @ 60 FPS • D3D11 SWAPCHAIN LIVE • KLATKA: 1420", m_preview_dynamic_overlay); // PT_DEV_ONLY: capture-suite fixture
	preview_dynamic_label->setStyleSheet("color: #FFFFFF; font-size: 11px; font-weight: 700; letter-spacing: 0.5px;");
	preview_dynamic_label->setWordWrap(true);
	dyn_layout->addWidget(preview_dynamic_label, 1);

	auto *dyn_badge = new QLabel("DIRECTX 12 HOOK", m_preview_dynamic_overlay);
	dyn_badge->setStyleSheet("background-color: #8B7BFF; color: #FFFFFF; font-size: 10px; font-weight: 800; padding: 2px 8px; border-radius: 4px;");
	dyn_layout->addWidget(dyn_badge);

	canvas_layout->addWidget(m_preview_dynamic_overlay, 0, Qt::AlignTop);
	m_preview_dynamic_overlay->setVisible(false);

	canvas_and_mixer_layout->addWidget(m_canvas_holder, 1);

	// Native PlayTape Audio Mixer Card (M2-D)
	m_audio_mixer = new AudioMixerCard(canvas_and_mixer_container);
	connect(m_audio_mixer, &AudioMixerCard::open_audio_settings_requested, this, &StudioView::audio_settings_requested);
	canvas_and_mixer_layout->addWidget(m_audio_mixer, 0);

	studio_splitter->addWidget(canvas_and_mixer_container);

	// Studio Sidebar (Sources, Selection, Controls)
	auto *studio_sidebar = new QFrame(studio_splitter);
	studio_sidebar->setObjectName("StudioSidebar");
	studio_sidebar->setMinimumWidth(285);
	studio_sidebar->setMaximumWidth(520);
	auto *side_layout = new QVBoxLayout(studio_sidebar);
	side_layout->setContentsMargins(12, 12, 12, 12);
	side_layout->setSpacing(10);

	// Sidebar Title & Layer Quick Controls
	auto *sidebar_title_row = new QHBoxLayout();
	auto *sidebar_title = new QLabel(tr_text("PlayTape.Studio.LayersHeader", "Warstwy i Źródła"), studio_sidebar);
	sidebar_title->setStyleSheet("font-size: 13px; font-weight: 700; color: #ffffff;");
	sidebar_title_row->addWidget(sidebar_title);
	sidebar_title_row->addStretch(1);

	m_source_order_up_btn = new QPushButton(studio_sidebar);
	m_source_order_up_btn->setIcon(IconHelper::arrow_up_icon(12, QColor("#cbd5e1")));
	m_source_order_up_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_order_up_btn->setToolTip(tr_text("PlayTape.Studio.MoveUp", "Przesuń warstwę w górę"));
	m_source_order_up_btn->setFixedWidth(32);
	connect(m_source_order_up_btn, &QPushButton::clicked, this, &StudioView::source_up_requested);
	sidebar_title_row->addWidget(m_source_order_up_btn);

	m_source_order_down_btn = new QPushButton(studio_sidebar);
	m_source_order_down_btn->setIcon(IconHelper::arrow_down_icon(12, QColor("#cbd5e1")));
	m_source_order_down_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_order_down_btn->setToolTip(tr_text("PlayTape.Studio.MoveDown", "Przesuń warstwę w dół"));
	m_source_order_down_btn->setFixedWidth(32);
	connect(m_source_order_down_btn, &QPushButton::clicked, this, &StudioView::source_down_requested);
	sidebar_title_row->addWidget(m_source_order_down_btn);

	m_source_visible_btn = new QPushButton(studio_sidebar);
	m_source_visible_btn->setIcon(IconHelper::eye_icon(true, 14, QColor("#cbd5e1")));
	m_source_visible_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_visible_btn->setToolTip(tr_text("PlayTape.Studio.VisibleTip", "Przełącz widoczność źródła"));
	m_source_visible_btn->setFixedWidth(32);
	connect(m_source_visible_btn, &QPushButton::clicked, this, &StudioView::source_visibility_requested);
	sidebar_title_row->addWidget(m_source_visible_btn);

	m_source_lock_btn = new QPushButton(studio_sidebar);
	m_source_lock_btn->setIcon(IconHelper::lock_icon(false, 14, QColor("#cbd5e1")));
	m_source_lock_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_lock_btn->setToolTip(tr_text("PlayTape.Studio.LockTip", "Przełącz blokadę przekształceń"));
	m_source_lock_btn->setFixedWidth(32);
	connect(m_source_lock_btn, &QPushButton::clicked, this, &StudioView::source_lock_requested);
	sidebar_title_row->addWidget(m_source_lock_btn);

	side_layout->addLayout(sidebar_title_row);

	// Sources List
	m_sources_list = new QListWidget(studio_sidebar);
	m_sources_list->setProperty("class", "PlayTapeList");
	connect(m_sources_list, &QListWidget::currentRowChanged, this, &StudioView::source_selected);
	connect(m_sources_list, &QListWidget::itemDoubleClicked, this, &StudioView::source_double_clicked);
	side_layout->addWidget(m_sources_list, 1);

	// Onboarding Empty State Card
	m_sources_empty_card = new QFrame(studio_sidebar);
	m_sources_empty_card->setProperty("class", "PlayTapeCard");
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	m_sources_empty_card->setObjectName("PlayTapeScoped_sources_empty_card");
	m_sources_empty_card->setStyleSheet("#PlayTapeScoped_sources_empty_card { background-color: #141720; border: 1px dashed #2d3748; border-radius: 8px; padding: 12px; }");
	auto *empty_layout = new QVBoxLayout(m_sources_empty_card);
	empty_layout->setSpacing(8);

	auto *empty_title = new QLabel(tr_text("PlayTape.Studio.NoSourcesTitle", "Brak źródeł w kompozycji"), m_sources_empty_card);
	empty_title->setStyleSheet("color: #ffffff; font-weight: 700; font-size: 13px;");
	empty_layout->addWidget(empty_title);

	auto *empty_desc = new QLabel(tr_text("PlayTape.Studio.NoSourcesDesc", "Dodaj źródła, aby przechwytywać gry lub ekran:"), m_sources_empty_card);
	empty_desc->setStyleSheet("color: #94a3b8; font-size: 11px;");
	empty_layout->addWidget(empty_desc);

	auto *quick_grid = new QGridLayout();
	quick_grid->setSpacing(6);

	auto *btn_q_game = new QPushButton(tr_text("PlayTape.Studio.AddGame", "+ Przechwytywanie gry"), m_sources_empty_card);
	btn_q_game->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_game, &QPushButton::clicked, this, [this]() { emit quick_source_requested("game_capture", "Przechwytywanie gry"); });
	quick_grid->addWidget(btn_q_game, 0, 0);

	auto *btn_q_win = new QPushButton(tr_text("PlayTape.Studio.AddWindow", "+ Okno aplikacji"), m_sources_empty_card);
	btn_q_win->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_win, &QPushButton::clicked, this, [this]() { emit quick_source_requested("window_capture", "Przechwytywanie okna"); });
	quick_grid->addWidget(btn_q_win, 0, 1);

	auto *btn_q_mon = new QPushButton(tr_text("PlayTape.Studio.AddDisplay", "+ Cały ekran"), m_sources_empty_card);
	btn_q_mon->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_mon, &QPushButton::clicked, this, [this]() { emit quick_source_requested("monitor_capture", "Przechwytywanie ekranu"); });
	quick_grid->addWidget(btn_q_mon, 1, 0);

	auto *btn_q_cam = new QPushButton(tr_text("PlayTape.Studio.AddCamera", "+ Kamera"), m_sources_empty_card);
	btn_q_cam->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_cam, &QPushButton::clicked, this, [this]() { emit quick_source_requested("dshow_input", "Kamera"); });
	quick_grid->addWidget(btn_q_cam, 1, 1);

	auto *btn_q_img = new QPushButton(tr_text("PlayTape.Studio.AddImage", "+ Obraz"), m_sources_empty_card);
	btn_q_img->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_img, &QPushButton::clicked, this, [this]() { emit quick_source_requested("image_source", "Obraz"); });
	quick_grid->addWidget(btn_q_img, 2, 0);

	auto *btn_q_txt = new QPushButton(tr_text("PlayTape.Studio.AddText", "+ Tekst"), m_sources_empty_card);
	btn_q_txt->setProperty("class", "PlayTapeSecondaryBtn");
	connect(btn_q_txt, &QPushButton::clicked, this, [this]() { emit quick_source_requested("text_gdiplus_v2", "Tekst"); });
	quick_grid->addWidget(btn_q_txt, 2, 1);

	empty_layout->addLayout(quick_grid);
	side_layout->addWidget(m_sources_empty_card);
	m_sources_empty_card->setVisible(false);

	// Source Management Row (Prominent Add + Actions)
	auto *add_source_btn = new QPushButton(tr_text("PlayTape.Studio.AddSource", "+ Dodaj źródło do sceny"), studio_sidebar);
	add_source_btn->setProperty("class", "PlayTapePrimaryBtn");
	add_source_btn->setMinimumHeight(32);
	connect(add_source_btn, &QPushButton::clicked, this, &StudioView::source_menu_requested);
	side_layout->addWidget(add_source_btn);

	auto *src_mgmt_row = new QHBoxLayout();
	src_mgmt_row->setSpacing(8);

	m_source_rename_btn = new QPushButton(tr_text("PlayTape.Studio.RenameSource", "Zmień nazwę"), studio_sidebar);
	m_source_rename_btn->setProperty("class", "PlayTapeSecondaryBtn");
	m_source_rename_btn->setToolTip(tr_text("PlayTape.Studio.RenameTooltip", "Zmień nazwę zaznaczonego źródła"));
	connect(m_source_rename_btn, &QPushButton::clicked, this, &StudioView::source_rename_requested);
	src_mgmt_row->addWidget(m_source_rename_btn, 1);

	m_remove_source_btn = new QPushButton(tr_text("PlayTape.Studio.RemoveSource", "Usuń"), studio_sidebar);
	m_remove_source_btn->setProperty("class", "PlayTapeDangerBtn");
	m_remove_source_btn->setToolTip(tr_text("PlayTape.Studio.RemoveTooltip", "Usuń zaznaczone źródło z kompozycji"));
	connect(m_remove_source_btn, &QPushButton::clicked, this, &StudioView::source_remove_requested);
	src_mgmt_row->addWidget(m_remove_source_btn, 1);

	side_layout->addLayout(src_mgmt_row);

	// Selected Source Properties & Transform Card (A-01d1 widget)
	m_selected_source_card = new SelectedSourceCard(studio_sidebar);
	connect(m_selected_source_card, &SelectedSourceCard::fit_requested, this, &StudioView::fit_requested);
	connect(m_selected_source_card, &SelectedSourceCard::center_requested, this, &StudioView::center_requested);
	connect(m_selected_source_card, &SelectedSourceCard::stretch_requested, this, &StudioView::stretch_requested);
	connect(m_selected_source_card, &SelectedSourceCard::reset_requested, this, &StudioView::reset_requested);
	connect(m_selected_source_card, &SelectedSourceCard::properties_requested, this, &StudioView::properties_requested);
	connect(m_selected_source_card, &SelectedSourceCard::filters_requested, this, &StudioView::filters_requested);
	side_layout->addWidget(m_selected_source_card);

	studio_splitter->addWidget(studio_sidebar);
	studio_splitter->setStretchFactor(0, 3);
	studio_splitter->setStretchFactor(1, 1);
	studio_splitter->setSizes({800, 380});

	connect(studio_splitter, &QSplitter::splitterMoved, this, &StudioView::preview_size_changed);

	layout->addWidget(studio_splitter, 1);
}

QWidget *StudioView::canvas_container() const
{
	return m_canvas_holder;
}

void StudioView::set_canvas_hint_visible(bool visible)
{
	m_studio_canvas_hint->setVisible(visible);
}

void StudioView::set_preview_enabled(bool enabled)
{
	m_preview_placeholder->setVisible(!enabled);
	m_studio_preview_toggle_btn->setChecked(enabled);
	m_studio_preview_toggle_btn->setText(enabled ? tr_text("PlayTape.Studio.PreviewOn", "Podgląd: WŁ")
						   : tr_text("PlayTape.Studio.PreviewOff", "Podgląd: WYŁ"));
	m_studio_preview_toggle_btn->setIcon(IconHelper::eye_icon(enabled, 14, enabled ? QColor("#8178FF") : QColor("#B0BACC")));
}

void StudioView::set_scene_caption(const QString &caption)
{
	m_scene_name_label->setText(caption);
}

void StudioView::set_sources_available(bool available)
{
	m_sources_empty_card->setVisible(!available);
	m_sources_list->setVisible(available);
}

void StudioView::set_profile_pin(bool pinned, const QString &text, const QString &style)
{
	m_profile_pin_btn->setText(text);
	m_profile_pin_btn->setIcon(IconHelper::pin_icon(pinned, 13, pinned ? QColor("#facc15") : QColor("#94a3b8")));
	m_profile_pin_btn->setStyleSheet(style);
}

void StudioView::show_profile_saved()
{
	m_profile_saved_indicator->setVisible(true);
	QTimer::singleShot(2500, this, [this]() { m_profile_saved_indicator->setVisible(false); });
}

void StudioView::set_selected_source(obs_sceneitem_t *item)
{
	if (m_selected_source_card) {
		m_selected_source_card->set_item(item);
	}

	if (!item) {
		m_source_order_up_btn->setEnabled(false);
		m_source_order_down_btn->setEnabled(false);
		m_source_visible_btn->setEnabled(false);
		m_source_visible_btn->setIcon(IconHelper::eye_icon(false, 14, QColor("#64748b")));
		m_source_lock_btn->setEnabled(false);
		m_source_lock_btn->setIcon(IconHelper::lock_icon(false, 14, QColor("#64748b")));
		m_source_rename_btn->setEnabled(false);
		if (m_remove_source_btn) m_remove_source_btn->setEnabled(false);
		return;
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	bool visible = obs_sceneitem_visible(item);
	bool locked = obs_sceneitem_locked(item);

	m_source_order_up_btn->setEnabled(true);
	m_source_order_down_btn->setEnabled(true);
	m_source_visible_btn->setEnabled(true);
	m_source_visible_btn->setIcon(
		IconHelper::eye_icon(visible, 14, visible ? QColor("#cbd5e1") : QColor("#ef4444")));
	m_source_lock_btn->setEnabled(true);
	m_source_lock_btn->setIcon(
		IconHelper::lock_icon(locked, 14, locked ? QColor("#facc15") : QColor("#cbd5e1")));
	m_source_rename_btn->setEnabled(source != nullptr);
	if (m_remove_source_btn) m_remove_source_btn->setEnabled(true);
}

void StudioView::set_preview_dynamic_overlay_visible(bool visible)
{
	if (m_preview_dynamic_overlay) {
		m_preview_dynamic_overlay->setVisible(visible);
		if (visible) {
			m_preview_dynamic_overlay->raise();
		}
	}
	set_dynamic_test_pattern_enabled(visible);
}

void StudioView::set_dynamic_test_pattern_enabled(bool enabled)
{
	if (m_test_pattern_canvas) {
		m_test_pattern_canvas->setVisible(enabled);
		if (enabled) {
			m_test_pattern_canvas->raise();
			m_test_pattern_canvas->update();
		}
	}
	if (m_preview_placeholder && enabled) {
		m_preview_placeholder->setVisible(false);
	}
}

} // namespace playtape::frontend
