#include "frontend/views/studio_view.hpp"

#include "core/config.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/studio_test_pattern_canvas.hpp"
#include "frontend/tr_text.hpp"
#include "frontend/views/selected_source_card.hpp"

#include <obs.h>

#include <QComboBox>
#include <QAction>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace playtape::frontend {

namespace {

QPushButton *make_quick_source_button(QWidget *parent, const char *object_name, const char *text_key,
				      const char *fallback, const char *tooltip_key, const char *tooltip)
{
	auto *button = new QPushButton(tr_text(text_key, fallback), parent);
	button->setObjectName(QString::fromLatin1(object_name));
	button->setProperty("class", "PlayTapeSecondaryBtn");
	button->setProperty("quickSource", true);
	button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	button->setMinimumHeight(30);
	button->setToolTip(tr_text(tooltip_key, tooltip));
	button->setAccessibleName(tr_text(tooltip_key, tooltip));
	return button;
}

} // namespace

StudioView::StudioView(QWidget *parent) : QWidget(parent)
{
	setObjectName("PlayTapeStudioView");
	setAttribute(Qt::WA_StyledBackground, true);
	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(12, 10, 12, 12);
	layout->setSpacing(10);

	build_top_bar(layout);

	// Main Studio Area: Canvas + Sidebar using QSplitter (M3-D)
	auto *studio_splitter = new QSplitter(Qt::Horizontal, this);
	studio_splitter->setHandleWidth(4);
	studio_splitter->setObjectName("PlayTapeStudioSplitter");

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
	m_preview_placeholder->setObjectName("PlayTapeStudioPreviewPlaceholder");
	auto *ph_layout = new QVBoxLayout(m_preview_placeholder);
	ph_layout->setAlignment(Qt::AlignCenter);
	ph_layout->setContentsMargins(20, 20, 20, 20);
	ph_layout->setSpacing(10);

	auto *ph_icon = new QLabel(m_preview_placeholder);
	ph_icon->setPixmap(IconHelper::eye_icon(false, 36, QColor("#8390A5")).pixmap(36, 36));
	ph_icon->setAlignment(Qt::AlignCenter);
	ph_layout->addWidget(ph_icon);

	auto *ph_title = new QLabel(tr_text("PlayTape.Studio.PreviewPausedTitle", "Podgląd sceny wstrzymany (oszczędzanie zasobów GPU)"), m_preview_placeholder);
	ph_title->setObjectName("PlayTapeStudioPreviewTitle");
	ph_title->setAlignment(Qt::AlignCenter);
	ph_title->setWordWrap(true);
	ph_title->setMaximumWidth(560);
	ph_layout->addWidget(ph_title);

	auto *ph_desc = new QLabel(tr_text("PlayTape.Studio.PreviewPausedDesc", "Przechwytywanie gry, bufor powtórek i sprzętowy enkoder działają w tle z pełną wydajnością."), m_preview_placeholder);
	ph_desc->setObjectName("PlayTapeStudioPreviewDescription");
	ph_desc->setAlignment(Qt::AlignCenter);
	ph_desc->setWordWrap(true);
	ph_desc->setMaximumWidth(620);
	ph_layout->addWidget(ph_desc);

	auto *preview_enable_btn = new QPushButton(tr_text("PlayTape.Studio.PreviewEnable", "Włącz podgląd"), m_preview_placeholder);
	preview_enable_btn->setObjectName("PlayTapeStudioPreviewEnable");
	preview_enable_btn->setIcon(IconHelper::eye_icon(true, 14, QColor("#FFFFFF")));
	preview_enable_btn->setProperty("class", "PlayTapePrimaryBtn");
	preview_enable_btn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
	preview_enable_btn->setMinimumHeight(34);
	preview_enable_btn->setMaximumWidth(420);
	preview_enable_btn->setToolTip(
		tr_text("PlayTape.Studio.PreviewEnableTip", "Włącz podgląd sceny w Studio"));
	preview_enable_btn->setAccessibleName(
		tr_text("PlayTape.Studio.PreviewEnableTip", "Włącz podgląd sceny w Studio"));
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
		tr_text("PlayTape.Studio.CanvasHint", "Podgląd sceny\nObraz pojawi się po wykryciu gry lub uruchomieniu przechwytywania."),
		m_canvas_holder
	);
	m_studio_canvas_hint->setAlignment(Qt::AlignCenter);
	m_studio_canvas_hint->setObjectName("PlayTapeStudioCanvasHint");
	m_studio_canvas_hint->setWordWrap(true);
	m_studio_canvas_hint->setMaximumWidth(560);
	canvas_layout->addWidget(m_studio_canvas_hint, 0, Qt::AlignCenter);

	// Dynamic Studio Preview Active HUD & Test Pattern (M4-F.2)
	m_preview_dynamic_overlay = new QFrame(m_canvas_holder);
	m_preview_dynamic_overlay->setObjectName("PlayTapeStudioPreviewOverlay");
	auto *dyn_layout = new QHBoxLayout(m_preview_dynamic_overlay);
	dyn_layout->setContentsMargins(10, 4, 10, 4);
	dyn_layout->setSpacing(10);

	auto *dyn_dot = new QLabel("●", m_preview_dynamic_overlay);
	dyn_dot->setObjectName("PlayTapeStudioPreviewDot");
	dyn_layout->addWidget(dyn_dot);

	auto *preview_dynamic_label = new QLabel("AKTYWNY PODGLĄD SCENY • 1920x1080 @ 60 FPS • D3D11 SWAPCHAIN LIVE • KLATKA: 1420", m_preview_dynamic_overlay); // PT_DEV_ONLY: capture-suite fixture
	preview_dynamic_label->setObjectName("PlayTapeStudioPreviewData");
	preview_dynamic_label->setWordWrap(true);
	dyn_layout->addWidget(preview_dynamic_label, 1);

	auto *dyn_badge = new QLabel("DIRECTX 12 HOOK", m_preview_dynamic_overlay);
	dyn_badge->setObjectName("PlayTapeStudioPreviewBadge");
	dyn_layout->addWidget(dyn_badge);

	canvas_layout->addWidget(m_preview_dynamic_overlay, 0, Qt::AlignTop);
	m_preview_dynamic_overlay->setVisible(false);

	canvas_and_mixer_layout->addWidget(m_canvas_holder, 1);
	m_scene_name_label = new QLabel(tr_text("PlayTape.Studio.SceneNone", "Scena: --"), canvas_and_mixer_container);
	m_scene_name_label->setProperty("class", "ptMixerSubtitle");
	canvas_and_mixer_layout->addWidget(m_scene_name_label);

	// AP-06a: the audio mixer is its own page now; the canvas keeps the full column height.

	studio_splitter->addWidget(canvas_and_mixer_container);

	// AP-06b: three columns like mock AP6 — scenes/sources (left), preview (center), properties (right).
	auto *studio_sidebar = new QFrame(this);
	studio_sidebar->setObjectName("StudioSidebar");
	studio_sidebar->setMinimumWidth(260);
	studio_sidebar->setMaximumWidth(360);
	auto *side_layout = new QVBoxLayout(studio_sidebar);
	side_layout->setContentsMargins(14, 14, 14, 14);
	side_layout->setSpacing(10);

	auto *properties_panel = new QFrame(this);
	properties_panel->setObjectName("PlayTapeStudioProperties");
	properties_panel->setMinimumWidth(285);
	properties_panel->setMaximumWidth(420);
	auto *right_layout = new QVBoxLayout(properties_panel);
	right_layout->setContentsMargins(14, 14, 14, 14);
	right_layout->setSpacing(10);
	auto *selected_heading = new QLabel(tr_text("PlayTape.Studio.SelectedHeader", "Wybrane źródło"), properties_panel);
	selected_heading->setProperty("class", "ptHeaderCaps");
	right_layout->addWidget(selected_heading);

	auto *scenes_heading = new QLabel(tr_text("PlayTape.Studio.ScenesHeader", "Sceny"), studio_sidebar);
	scenes_heading->setProperty("class", "ptHeaderCaps");
	side_layout->addWidget(scenes_heading);

	// Scene selection: the user picks, creates, renames or removes a scene here.
	auto *scene_row = new QHBoxLayout();
	scene_row->setSpacing(6);
	m_scene_combo = new QComboBox(studio_sidebar);
	m_scene_combo->setObjectName("PlayTapeStudioSceneCombo");
	m_scene_combo->setEnabled(false);
	m_scene_combo->setMinimumWidth(108);
	m_scene_combo->setMaximumWidth(300);
	m_scene_combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_scene_combo->setToolTip(tr_text("PlayTape.Studio.SceneComboTip", "Przełącz scenę kompozycji (źródła i układ)"));
	m_scene_combo->setAccessibleName(tr_text("PlayTape.Studio.SceneLabel", "Scena"));
	connect(m_scene_combo, &QComboBox::currentTextChanged, this, [this](const QString &name) {
		if (!name.isEmpty()) {
			m_scene_combo->setToolTip(name);
			emit scene_name_selected(name);
		}
	});
	scene_row->addWidget(m_scene_combo, 1);

	auto *new_scene = new QToolButton(studio_sidebar);
	new_scene->setObjectName("PlayTapeStudioSceneNew");
	new_scene->setMinimumHeight(34);
	new_scene->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	new_scene->setText(tr_text("PlayTape.Studio.SceneNew", "+ Nowa scena"));
	new_scene->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
	new_scene->setFocusPolicy(Qt::StrongFocus);
	new_scene->setIcon(IconHelper::plus_icon(18));
	new_scene->setIconSize(QSize(18, 18));
	const auto new_scene_label = tr_text("PlayTape.Studio.SceneNewTip", "Utwórz nową scenę");
	new_scene->setToolTip(new_scene_label);
	new_scene->setAccessibleName(new_scene_label);
	connect(new_scene, &QToolButton::clicked, this, &StudioView::scene_new_requested);

	m_scene_actions_btn = new QToolButton(studio_sidebar);
	m_scene_actions_btn->setObjectName("PlayTapeStudioSceneActions");
	m_scene_actions_btn->setFixedSize(38, 38);
	m_scene_actions_btn->setFocusPolicy(Qt::StrongFocus);
	m_scene_actions_btn->setIcon(IconHelper::more_vert_icon(18));
	m_scene_actions_btn->setIconSize(new_scene->iconSize());
	const auto scene_actions_label = tr_text("PlayTape.Studio.SceneActions", "Opcje sceny");
	m_scene_actions_btn->setToolTip(scene_actions_label);
	m_scene_actions_btn->setAccessibleName(scene_actions_label);
	m_scene_actions_btn->setEnabled(false);

	auto *scene_menu = new QMenu(m_scene_actions_btn);
	scene_menu->setObjectName("PlayTapeStudioSceneMenu");
	m_scene_rename = scene_menu->addAction(tr_text("PlayTape.Studio.SceneRename", "Zmień nazwę sceny..."));
	m_scene_remove = scene_menu->addAction(tr_text("PlayTape.Studio.SceneDelete", "Usuń scenę..."));
	m_scene_rename->setEnabled(false);
	m_scene_remove->setEnabled(false);
	connect(m_scene_rename, &QAction::triggered, this, &StudioView::scene_rename_requested);
	connect(m_scene_remove, &QAction::triggered, this, &StudioView::scene_delete_requested);
	m_scene_actions_btn->setMenu(scene_menu);
	m_scene_actions_btn->setPopupMode(QToolButton::InstantPopup);
	scene_row->addWidget(m_scene_actions_btn);

	m_scene_combo->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_scene_combo, &QComboBox::customContextMenuRequested, scene_menu, [this, scene_menu](const QPoint &pos) {
		if (m_scene_actions_btn->isEnabled()) {
			scene_menu->popup(m_scene_combo->mapToGlobal(pos));
		}
	});
	setTabOrder(m_scene_combo, new_scene);
	setTabOrder(new_scene, m_scene_actions_btn);
	side_layout->addLayout(scene_row);
	side_layout->addWidget(new_scene);

	// Sidebar Title & Layer Quick Controls
	auto *sidebar_title_row = new QHBoxLayout();
	auto *sidebar_title = new QLabel(tr_text("PlayTape.Studio.LayersCaption", "Warstwy"), studio_sidebar);
	sidebar_title->setObjectName("PlayTapeStudioSourcesTitle");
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

	right_layout->addLayout(sidebar_title_row);

	auto *sources_heading = new QLabel(tr_text("PlayTape.Studio.SourcesHeader", "Źródła"), studio_sidebar);
	sources_heading->setProperty("class", "ptHeaderCaps");
	side_layout->addWidget(sources_heading);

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
	auto *empty_layout = new QVBoxLayout(m_sources_empty_card);
	empty_layout->setContentsMargins(10, 10, 10, 10);
	empty_layout->setSpacing(6);

	auto *empty_title = new QLabel(tr_text("PlayTape.Studio.NoSourcesTitle", "Brak źródeł w kompozycji"), m_sources_empty_card);
	empty_title->setObjectName("PlayTapeStudioEmptyTitle");
	empty_title->setWordWrap(true);
	empty_layout->addWidget(empty_title);

	auto *empty_desc = new QLabel(tr_text("PlayTape.Studio.NoSourcesDesc", "Dodaj źródła, aby przechwytywać gry lub ekran:"), m_sources_empty_card);
	empty_desc->setObjectName("PlayTapeStudioEmptyDescription");
	empty_desc->setWordWrap(true);
	empty_layout->addWidget(empty_desc);

	auto *quick_grid = new QGridLayout();
	quick_grid->setContentsMargins(0, 0, 0, 0);
	quick_grid->setHorizontalSpacing(8);
	quick_grid->setVerticalSpacing(6);
	quick_grid->setColumnStretch(0, 1);
	quick_grid->setColumnStretch(1, 1);

	auto *btn_q_game = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddGame", "PlayTape.Studio.AddGame", "+ Gra",
		"PlayTape.Studio.AddGameTip", "Przechwytywanie gry");
	connect(btn_q_game, &QPushButton::clicked, this, [this]() { add_quick_source("game_capture", "Przechwytywanie gry"); });
	quick_grid->addWidget(btn_q_game, 0, 0);

	auto *btn_q_win = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddWindow", "PlayTape.Studio.AddWindow", "+ Okno",
		"PlayTape.Studio.AddWindowTip", "Przechwytywanie okna aplikacji");
	connect(btn_q_win, &QPushButton::clicked, this, [this]() { add_quick_source("window_capture", "Przechwytywanie okna"); });
	quick_grid->addWidget(btn_q_win, 0, 1);

	auto *btn_q_mon = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddDisplay", "PlayTape.Studio.AddDisplay", "+ Ekran",
		"PlayTape.Studio.AddDisplayTip", "Przechwytywanie całego ekranu");
	connect(btn_q_mon, &QPushButton::clicked, this, [this]() { add_quick_source("monitor_capture", "Przechwytywanie ekranu"); });
	quick_grid->addWidget(btn_q_mon, 1, 0);

	auto *btn_q_cam = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddCamera", "PlayTape.Studio.AddCamera", "+ Kamera",
		"PlayTape.Studio.AddCameraTip", "Dodaj kamerę internetową");
	connect(btn_q_cam, &QPushButton::clicked, this, [this]() { add_camera_or_overlay(false); });
	quick_grid->addWidget(btn_q_cam, 1, 1);

	auto *btn_q_img = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddImage", "PlayTape.Studio.AddImage", "+ Obraz",
		"PlayTape.Studio.AddImageTip", "Dodaj obraz lub logo");
	connect(btn_q_img, &QPushButton::clicked, this, [this]() { add_quick_source("image_source", "Obraz"); });
	quick_grid->addWidget(btn_q_img, 2, 0);

	auto *btn_q_txt = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddText", "PlayTape.Studio.AddText", "+ Tekst",
		"PlayTape.Studio.AddTextTip", "Dodaj napis na scenie");
	connect(btn_q_txt, &QPushButton::clicked, this, [this]() { add_quick_source("text_gdiplus_v2", "Tekst"); });
	quick_grid->addWidget(btn_q_txt, 2, 1);

	auto *btn_q_overlay = make_quick_source_button(
		m_sources_empty_card, "PlayTapeStudioAddOverlay", "PlayTape.Studio.AddOverlay", "+ Nakładka",
		"PlayTape.Studio.AddOverlayTip", "Dodaj nakładkę z adresu URL (Browser Source)");
	connect(btn_q_overlay, &QPushButton::clicked, this, [this]() { add_camera_or_overlay(true); });
	quick_grid->addWidget(btn_q_overlay, 3, 0, 1, 2);

	empty_layout->addLayout(quick_grid);
	side_layout->addWidget(m_sources_empty_card);
	m_sources_empty_card->setVisible(false);

	// Source Management Row (Prominent Add + Actions)
	auto *add_source_btn = new QPushButton(tr_text("PlayTape.Studio.AddSource", "+ Dodaj źródło"), studio_sidebar);
	add_source_btn->setObjectName("PlayTapeStudioAddSource");
	add_source_btn->setProperty("class", "PlayTapePrimaryBtn");
	add_source_btn->setMinimumHeight(32);
	add_source_btn->setToolTip(tr_text("PlayTape.Studio.AddSourceTip", "Dodaj źródło do sceny"));
	connect(add_source_btn, &QPushButton::clicked, this, &StudioView::show_add_source_menu);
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
	right_layout->addWidget(m_selected_source_card);
	right_layout->addStretch(1);
	set_selected_source(nullptr);

	studio_splitter->insertWidget(0, studio_sidebar);
	studio_splitter->addWidget(properties_panel);
	studio_splitter->setStretchFactor(0, 0);
	studio_splitter->setStretchFactor(1, 3);
	studio_splitter->setStretchFactor(2, 0);
	studio_splitter->setSizes({300, 760, 320});

	connect(studio_splitter, &QSplitter::splitterMoved, this, &StudioView::preview_size_changed);

	layout->addWidget(studio_splitter, 1);
}

void StudioView::build_top_bar(QVBoxLayout *layout)
{
	// Studio Top Bar (Profile selection, scene info, save profile)
	auto *studio_top_bar = new QFrame(this);
	studio_top_bar->setProperty("class", "PlayTapeCard");
	// UX-16: scoped, so the rule does not cascade onto child labels/buttons
	studio_top_bar->setObjectName("PlayTapeScoped_studio_top_bar");
	studio_top_bar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
	auto *top_bar_layout = new QHBoxLayout(studio_top_bar);
	top_bar_layout->setContentsMargins(0, 0, 0, 0);
	top_bar_layout->setSpacing(6);

	auto *profile_lbl = new QLabel(tr_text("PlayTape.Profile.Header", "Profil:"), studio_top_bar);
	profile_lbl->setObjectName("PlayTapeStudioProfileLabel");
	profile_lbl->setToolTip(tr_text(
		"PlayTape.Profile.HeaderTip",
		"Profil gry: ustawienia nagrywania i dźwięku dla tej gry. Scena kompozycji to układ źródeł w Studio."));
	top_bar_layout->addWidget(profile_lbl);

	m_profile_combo = new QComboBox(studio_top_bar);
	m_profile_combo->setMinimumWidth(150);
	m_profile_combo->setMaximumWidth(420);
	m_profile_combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
	connect(m_profile_combo, &QComboBox::currentIndexChanged, this, &StudioView::profile_index_changed);
	connect(m_profile_combo, &QComboBox::currentIndexChanged, this,
		[this]() { refresh_profile_tooltip(); });
	top_bar_layout->addWidget(m_profile_combo);


	auto *profile_save_btn = new QPushButton(tr_text("PlayTape.Profile.Save", "Zapisz"), studio_top_bar);
	profile_save_btn->setIcon(IconHelper::save_icon(14, QColor("#cbd5e1")));
	profile_save_btn->setProperty("class", "PlayTapeSecondaryBtn");
	connect(profile_save_btn, &QPushButton::clicked, this, &StudioView::profile_save_requested);
	top_bar_layout->addWidget(profile_save_btn);

	m_profile_pin_btn = new QPushButton(tr_text("PlayTape.Profile.Pin", "Przypnij"), studio_top_bar);
	m_profile_pin_btn->setObjectName("PlayTapeStudioProfilePin");
	m_profile_pin_btn->setProperty("profilePinned", false);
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
	m_profile_saved_indicator->setObjectName("PlayTapeStudioSaved");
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
	m_scene_name_label->setToolTip(caption);
}

void StudioView::set_scenes(const QStringList &names, const QString &current)
{
	if (!m_scene_combo) {
		return;
	}
	const QSignalBlocker blocker(m_scene_combo);
	m_scene_combo->clear();
	m_scene_combo->addItems(names);
	const int index = m_scene_combo->findText(current);
	if (index >= 0) {
		m_scene_combo->setCurrentIndex(index);
	}
	const bool has_scene = m_scene_combo->currentIndex() >= 0;
	m_scene_combo->setEnabled(has_scene);
	m_scene_combo->setToolTip(has_scene ? m_scene_combo->currentText() : tr_text("PlayTape.Studio.SceneComboTip", "Przełącz scenę"));
	m_scene_actions_btn->setEnabled(has_scene);
	m_scene_rename->setEnabled(has_scene);
	m_scene_remove->setEnabled(m_scene_combo->count() > 1);
}

void StudioView::refresh_profile_tooltip()
{
	const int index = m_profile_combo->currentIndex();
	const QString full = index >= 0 ? m_profile_combo->itemData(index, Qt::ToolTipRole).toString() : QString();
	m_profile_combo->setToolTip(full.isEmpty() ? m_profile_combo->currentText() : full);
}

void StudioView::set_sources_available(bool available)
{
	m_sources_empty_card->setVisible(!available);
	m_sources_list->setVisible(available);
}

void StudioView::set_profile_pin(bool pinned, const QString &text)
{
	m_profile_pin_btn->setText(text);
	m_profile_pin_btn->setIcon(IconHelper::pin_icon(pinned, 13, pinned ? QColor("#facc15") : QColor("#94a3b8")));
	if (m_profile_pin_btn->property("profilePinned").toBool() != pinned) {
		m_profile_pin_btn->setProperty("profilePinned", pinned);
		m_profile_pin_btn->style()->unpolish(m_profile_pin_btn);
		m_profile_pin_btn->style()->polish(m_profile_pin_btn);
		m_profile_pin_btn->update();
	}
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
		m_selected_source_card->setVisible(true); // AP-06b: the properties panel stays visible (mock AP6), showing its empty state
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
