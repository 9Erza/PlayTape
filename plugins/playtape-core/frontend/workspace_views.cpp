// A-01: the four main views of the workspace (Games, Clips, Studio, Settings): creation and
// signal wiring, moved out of playtape_workspace.cpp.

#include "playtape_workspace.hpp"
#include "../core/hotkey_manager.hpp"
#include "audio_mixer_card.hpp"
#include "clip_library_widget.hpp"
#include "tr_text.hpp"
#include "views/clips_view.hpp"
#include "clip_player_view.hpp"
#include "views/games_view.hpp"
#include "views/settings/application_page.hpp"
#include "views/settings/audio_page.hpp"
#include "views/settings/diagnostics_page.hpp"
#include "views/settings/hotkeys_page.hpp"
#include "views/settings/recording_page.hpp"
#include "views/settings/smart_clips_page.hpp"
#include "views/studio_view.hpp"
#include "../core/config.hpp"
#include "../core/clip_index_manager.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/recording_diagnostics.hpp"
#include "../core/service_manager.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMainWindow>
#include <QScrollArea>
#include <QStackedWidget>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QUrl>
#include <QVBoxLayout>

namespace playtape::frontend {

void PlayTapeWorkspace::setup_player_view()
{
	m_player_view = new ClipPlayerView(this);
	connect(m_player_view, &ClipPlayerView::back_requested, this, [this]() { switch_tab(WorkspaceTab::Clips); });
	connect(m_player_view, &ClipPlayerView::edit_requested, this, &PlayTapeWorkspace::open_clip_editor);
	connect(m_player_view, &ClipPlayerView::diagnostics_requested, this,
		&PlayTapeWorkspace::on_nav_diagnostics_clicked);
	connect(m_player_view, &ClipPlayerView::copy_file_requested, this, [](const QString &path) {
		auto *mime = new QMimeData;
		mime->setUrls({QUrl::fromLocalFile(path)});
		QGuiApplication::clipboard()->setMimeData(mime);
	});
}

// AP-06a: the mixer is its own page (mock AP5) instead of a strip under the Studio canvas.
void PlayTapeWorkspace::setup_mixer_view()
{
	auto *page = new QWidget(this);
	page->setObjectName("PlayTapeMixerView");
	setAttribute(Qt::WA_StyledBackground, true);
	auto *outer = new QVBoxLayout(page);
	outer->setContentsMargins(24, 24, 24, 20);
	auto *scroll = new QScrollArea(page);
	scroll->setWidgetResizable(true);
	scroll->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setStyleSheet("QScrollArea, QWidget#qt_scrollarea_viewport { background: transparent; border: none; }");
	auto *content = new QWidget();
	content->setMaximumWidth(1440);
	auto *layout = new QVBoxLayout(content);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(14);
	auto *title = new QLabel(tr_text("PlayTape.Nav.MixerPage", "Mikser audio"), content);
	title->setObjectName("PlayTapeMixerPageTitle");
	layout->addWidget(title);
	auto *subtitle = new QLabel(
		tr_text("PlayTape.Mixer.PageSubtitle",
			"Kanały nagrywane do klipów. Poziomy odświeżają się tylko, gdy ten ekran jest widoczny — ukryty mikser nic nie kosztuje w spoczynku."),
		content);
	subtitle->setProperty("class", "ptMixerSubtitle");
	subtitle->setWordWrap(true);
	layout->addWidget(subtitle);
	m_audio_mixer_card = new AudioMixerCard(content);
	m_audio_mixer_card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
	connect(m_audio_mixer_card, &AudioMixerCard::open_audio_settings_requested, this,
		&PlayTapeWorkspace::on_open_audio_settings_requested);
	layout->addWidget(m_audio_mixer_card);
	auto *hint = new QFrame(content);
	hint->setProperty("class", "ptMixerChannel");
	auto *hint_layout = new QHBoxLayout(hint);
	hint_layout->setContentsMargins(12, 8, 12, 8);
	auto *hint_text = new QLabel(
		tr_text("PlayTape.Mixer.PageHint",
			"Wydajność: poziomy są rysowane tylko dla widocznych kanałów i z ograniczoną częstotliwością, więc koszt interfejsu nie wpływa na nagrywanie."),
		hint);
	hint_text->setProperty("class", "ptInfoText");
	hint_text->setWordWrap(true);
	hint_layout->addWidget(hint_text, 1);
	layout->addWidget(hint);
	layout->addStretch(1);
	scroll->setWidget(content);
	outer->addWidget(scroll);
	m_mixer_view = page;
}

void PlayTapeWorkspace::setup_games_view()
{
	m_games_view_page = new GamesView(this);
	m_games_view = m_games_view_page;
	connect(m_games_view_page, &GamesView::save_replay_requested, this, &PlayTapeWorkspace::on_save_replay_clicked);
	connect(m_games_view_page, &GamesView::toggle_replay_requested, this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	connect(m_games_view_page, &GamesView::open_studio_requested, this, &PlayTapeWorkspace::on_nav_studio_clicked);
	connect(m_games_view_page, &GamesView::open_clips_requested, this, &PlayTapeWorkspace::on_nav_clips_clicked);
	connect(m_games_view_page, &GamesView::open_settings_requested, this, [this]() {
		switch_tab(WorkspaceTab::Settings);
		m_settings_nav_list->setCurrentRow(0);
	});
	// D-01a: the user decides about an unknown app in the foreground.
	connect(m_games_view_page, &GamesView::mark_game_requested, this, []() {
		ServiceManager::instance().discovery_service().mark_candidate_as_game();
	});
	connect(m_games_view_page, &GamesView::ignore_game_requested, this, [this]() {
		ServiceManager::instance().discovery_service().ignore_candidate();
		if (m_games_view_page) m_games_view_page->set_candidate(QString(), QString());
	});
	connect(m_games_view_page, &GamesView::open_audio_settings_requested, this, [this]() {
		switch_tab(WorkspaceTab::Settings);
		if (m_settings_nav_list) {
			m_settings_nav_list->setCurrentRow(1); // Audio page
		}
	});
	m_games_view_page->set_studio_available(true);
	connect(m_games_view_page, &GamesView::open_smart_settings_requested, this, [this]() {
		switch_tab(WorkspaceTab::Settings);
		if (m_settings_nav_list) m_settings_nav_list->setCurrentRow(3); // Smart Clips page
	});
	connect(m_games_view_page, &GamesView::recent_play_requested, this, &PlayTapeWorkspace::open_clip_player);
	connect(m_games_view_page, &GamesView::recent_edit_requested, this, &PlayTapeWorkspace::open_clip_editor);
	connect(m_games_view_page, &GamesView::short_clip_requested, this, [this]() {
		core::HotkeyManager::instance().trigger_hotkey(core::PlayTapeHotkeyId::SaveShortReplay, true);
	});
	connect(m_games_view_page, &GamesView::mark_moment_requested, this, [this]() {
		core::HotkeyManager::instance().trigger_hotkey(core::PlayTapeHotkeyId::MarkMoment, true);
	});
}
void PlayTapeWorkspace::setup_clips_view()
{
	auto *clips_view = new ClipsView(this);
	m_clips_view = clips_view;
	m_clip_library = clips_view->library();
	connect(m_clip_library, &ClipLibraryWidget::capture_requested, this, &PlayTapeWorkspace::on_nav_games_clicked);
	connect(clips_view, &ClipsView::edit_clip_requested, this, &PlayTapeWorkspace::open_clip_editor);
	connect(clips_view, &ClipsView::play_clip_requested, this, &PlayTapeWorkspace::open_clip_player);
}

void PlayTapeWorkspace::setup_studio_view()
{
	m_studio_view = new StudioView(this);
	// Preview is an explicit, temporary Studio action; never restore it from a previous session.
	Config::instance().data().preview_enabled = false;
	m_studio_view->set_preview_enabled(false);
	connect_studio_profile_signals();
	connect_studio_source_signals();
	connect_studio_scene_signals();
}

void PlayTapeWorkspace::connect_studio_profile_signals()
{
	connect(m_studio_view, &StudioView::profile_index_changed, this, &PlayTapeWorkspace::on_profile_combo_changed);
	connect(m_studio_view, &StudioView::profile_save_requested, this, &PlayTapeWorkspace::on_profile_save_clicked);
	connect(m_studio_view, &StudioView::profile_pin_requested, this, &PlayTapeWorkspace::on_profile_pin_clicked);
	connect(m_studio_view, &StudioView::profile_new_requested, this, &PlayTapeWorkspace::on_profile_new_clicked);
#ifdef PLAYTAPE_DEV_TOOLS
	connect(m_studio_view, &StudioView::composition_doctor_requested, this, &PlayTapeWorkspace::on_composition_doctor_clicked);
#endif
}

// Source list actions: selection, visibility, order, transform shortcuts, properties.
void PlayTapeWorkspace::connect_studio_source_signals()
{
	connect(m_studio_view, &StudioView::source_up_requested, this, &PlayTapeWorkspace::on_source_order_up_clicked);
	connect(m_studio_view, &StudioView::source_down_requested, this, &PlayTapeWorkspace::on_source_order_down_clicked);
	connect(m_studio_view, &StudioView::source_visibility_requested, this, &PlayTapeWorkspace::on_source_toggle_visible_clicked);
	connect(m_studio_view, &StudioView::source_lock_requested, this, &PlayTapeWorkspace::on_source_toggle_lock_clicked);
	connect(m_studio_view, &StudioView::source_selected, this, &PlayTapeWorkspace::on_source_item_selected);
	connect(m_studio_view, &StudioView::source_double_clicked, this, &PlayTapeWorkspace::on_source_item_double_clicked);
	connect(m_studio_view, &StudioView::source_rename_requested, this, [this]() {
		m_studio_view->rename_source(selected_scene_item());
	});
	connect(m_studio_view, &StudioView::source_remove_requested, this, [this]() {
		m_studio_view->remove_source(selected_scene_item());
	});
	connect(m_studio_view, &StudioView::fit_requested, this, [this]() {
		m_studio_view->fit_source(get_active_or_selected_scene_item());
	});
	connect(m_studio_view, &StudioView::center_requested, this, [this]() {
		m_studio_view->center_source(get_active_or_selected_scene_item());
	});
	connect(m_studio_view, &StudioView::stretch_requested, this, [this]() {
		m_studio_view->stretch_source(get_active_or_selected_scene_item());
	});
	connect(m_studio_view, &StudioView::reset_requested, this, [this]() {
		m_studio_view->reset_source(get_active_or_selected_scene_item());
	});
	connect(m_studio_view, &StudioView::properties_requested, this, [this]() {
		m_studio_view->open_source_properties(selected_scene_item());
	});
	connect(m_studio_view, &StudioView::filters_requested, this, [this]() {
		m_studio_view->open_source_filters(selected_scene_item());
	});
	connect(m_studio_view, &StudioView::source_list_changed, this, &PlayTapeWorkspace::refresh_sources_list);
	connect(m_studio_view, &StudioView::source_add_failed, this,
		[this](const QString &message) { show_notification(message, true); });
	connect(m_studio_view, &StudioView::aspect_mode_applied, this, [this](int index) {
		if (m_games_view_page) {
			m_games_view_page->set_aspect_index(index);
		}
	});
}

// Preview, scene list and scene actions.
void PlayTapeWorkspace::connect_studio_scene_signals()
{
	connect(m_studio_view, &StudioView::preview_requested, this, &PlayTapeWorkspace::set_preview_display_enabled);
	connect(m_studio_view, &StudioView::scene_name_selected, this, &PlayTapeWorkspace::on_scene_name_selected);
	connect(m_studio_view, &StudioView::scene_new_requested, this, &PlayTapeWorkspace::on_scene_new_requested);
	connect(m_studio_view, &StudioView::scene_rename_requested, this, &PlayTapeWorkspace::on_scene_rename_requested);
	connect(m_studio_view, &StudioView::scene_delete_requested, this, &PlayTapeWorkspace::on_scene_delete_requested);
	connect(m_studio_view, &StudioView::preview_size_changed, this, []() {
		if (s_main_window && Config::instance().data().preview_enabled) {
			QMetaObject::invokeMethod(s_main_window, "setPreviewScalingWindow");
		}
	});
}

namespace {


// A heading plus the page, in a scroll area with an opaque background: a transparent viewport
// left stale pixels from the previous page after switching to a shorter one.
QScrollArea *make_scroll_page(QWidget *parent, const QString &heading, QWidget *card)
{
	auto *scroll = new QScrollArea(parent);
	scroll->setWidgetResizable(true);
	scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	scroll->setFrameShape(QFrame::NoFrame);
	scroll->setObjectName("PlayTapeSettingsScroll");

	auto *page = new QWidget();
	auto *layout = new QVBoxLayout(page);
	layout->setContentsMargins(0, 0, 16, 16);
	layout->setSpacing(16);
	auto *title = new QLabel(heading, page);
	title->setObjectName("PlayTapeSettingsHeading");
	title->setWordWrap(true);
	layout->addWidget(title);
	layout->addWidget(card);
	layout->addStretch(1);
	scroll->setWidget(page);
	return scroll;
}

} // namespace

// AP-07a: library usage mini-card under the settings navigation (real index size + Config limit).
void PlayTapeWorkspace::update_settings_library_card()
{
	if (!m_settings_library_title || !m_settings_library_sub) return;
	uint64_t total_bytes = 0;
	for (const auto &clip : core::ClipIndexManager::instance().get_all_clips()) total_bytes += clip.file_size_bytes;
	const double used_gb = static_cast<double>(total_bytes) / 1073741824.0;
	m_settings_library_title->setText(
		tr_text("PlayTape.Settings.LibraryCardTitle", "Biblioteka · %1 GB").arg(QString::number(used_gb, 'f', 1)));
	const int limit_gb = Config::instance().data().library_limit_gb;
	const QString limit_text = limit_gb > 0
								   ? tr_text("PlayTape.Settings.LibraryCardLimit", "limit %1 GB").arg(limit_gb)
								   : tr_text("PlayTape.Settings.LibraryCardNoLimit", "bez limitu");
	const QString folder = QString::fromStdString(core::RecordingDiagnosticsService::recordings_folder());
	m_settings_library_sub->setText(limit_text + " · " + folder);
}

void PlayTapeWorkspace::setup_settings_view()
{
	m_settings_view = new QWidget(this);
	m_settings_view->setObjectName("PlayTapeSettingsView");
	m_settings_view->setAttribute(Qt::WA_StyledBackground, true);
	auto *outer_layout = new QHBoxLayout(m_settings_view);
	outer_layout->setContentsMargins(20, 16, 20, 16);
	outer_layout->setSpacing(16);

	m_settings_nav_list = new QListWidget(m_settings_view);
	m_settings_nav_list->setFixedWidth(220);
	m_settings_nav_list->setMinimumHeight(292); // six categories at the A+ item height
	m_settings_nav_list->setProperty("class", "ptSettingsNav");
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavRecording", "🎥  Nagrywanie"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavAudio", "🔊  Dźwięk"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavHotkeys", "⌨  Skróty klawiszowe"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavSmart", "⚡  Smart Clips"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavApp", "⚙  Aplikacja"));
	m_settings_nav_list->addItem(tr_text("PlayTape.Ws.NavDiag", "🛠  Diagnostyka"));
	auto *left_column = new QWidget(m_settings_view);
	auto *left_layout = new QVBoxLayout(left_column);
	left_layout->setContentsMargins(0, 0, 0, 0);
	left_layout->setSpacing(12);
	left_layout->addWidget(m_settings_nav_list);
	auto *library_card = new QFrame(left_column);
	library_card->setObjectName("PlayTapeSettingsLibraryCard");
	library_card->setProperty("class", "PlayTapeCard");
	auto *library_layout = new QVBoxLayout(library_card);
	library_layout->setContentsMargins(14, 12, 14, 12);
	library_layout->setSpacing(4);
	m_settings_library_title = new QLabel(library_card);
	m_settings_library_title->setProperty("class", "ptDiagValue");
	m_settings_library_title->setWordWrap(true);
	library_layout->addWidget(m_settings_library_title);
	m_settings_library_sub = new QLabel(library_card);
	m_settings_library_sub->setProperty("class", "ptCaptionDim");
	m_settings_library_sub->setWordWrap(true);
	library_layout->addWidget(m_settings_library_sub);
	left_layout->addWidget(library_card);
	left_layout->addStretch(1);
	outer_layout->addWidget(left_column);

	m_settings_stack = new QStackedWidget(m_settings_view);
	// Keep the page area opaque so switching between differently sized
	// settings pages cannot leave fragments of the previous page behind.
	m_settings_stack->setObjectName("PlayTapeSettingsStack");
	connect(m_settings_nav_list, &QListWidget::currentRowChanged, this, &PlayTapeWorkspace::on_settings_category_changed);

	QWidget *content = m_settings_stack;
	setup_recording_page(content);
	setup_audio_page(content);
	setup_hotkeys_page(content);
	setup_application_page(content);
	setup_diagnostics_page(content);
	setup_smart_clips_page(content);

	// Pages in the order of the category list.
	m_settings_stack->addWidget(m_recording_page);
	m_settings_stack->addWidget(make_scroll_page(m_settings_stack, tr_text("PlayTape.Ws.PageAudio", "Dźwięk, Mikrofon i Miksowanie"), m_audio_settings_page));
	m_settings_stack->addWidget(make_scroll_page(m_settings_stack, tr_text("PlayTape.Ws.PageHotkeys", "Globalne Skróty Klawiszowe"), m_hotkeys_page));
	m_settings_stack->addWidget(make_scroll_page(m_settings_stack, tr_text("PlayTape.Ws.PageSmart", "Smart Clips — Automatyczne Zdarzenia z Gier"), m_smart_clips_page));
	m_settings_stack->addWidget(make_scroll_page(m_settings_stack, tr_text("PlayTape.Ws.PageApp", "Ustawienia Aplikacji i Działanie w Tle"), m_application_settings_page));
	m_settings_stack->addWidget(make_scroll_page(m_settings_stack, tr_text("PlayTape.Ws.PageDiag", "Aktualizacje, Diagnostyka i Stan Systemu"), m_diagnostics_page));

	outer_layout->addWidget(m_settings_stack, 1);
	m_settings_nav_list->setCurrentRow(0);
	m_hotkeys_page->update_descriptions(Config::instance().data().replay_buffer_seconds);
}

// Recording parameters and output folder (A-01a page).
void PlayTapeWorkspace::setup_recording_page(QWidget *parent)
{
	m_recording_page = new RecordingSettingsPage(parent);
	connect(m_recording_page, &RecordingSettingsPage::notification_requested, this, &PlayTapeWorkspace::show_banner);
	connect(m_recording_page, &RecordingSettingsPage::replay_duration_changed, this, [this](int seconds) {
		m_hotkeys_page->update_descriptions(static_cast<uint32_t>(seconds));
		update_hotkey_labels();
	});
	connect(m_recording_page, &RecordingSettingsPage::auto_replay_changed, this,
		[this](bool enabled) { m_auto_replay_toggle_btn->setChecked(enabled); });
}

// Audio & microphone settings (M2-D).
void PlayTapeWorkspace::setup_audio_page(QWidget *parent)
{
	m_audio_settings_page = new AudioSettingsPage(parent);
	connect(m_audio_settings_page, &AudioSettingsPage::mixer_changed, this, [this]() {
		if (auto *mixer = audio_mixer()) mixer->refresh_mixer_state();
	});
	connect(m_audio_settings_page, &AudioSettingsPage::advanced_filters_requested, this, [this]() {
		if (auto *mixer = audio_mixer()) mixer->on_mic_filters_clicked();
	});
}

// Global hotkeys (M3-B).
void PlayTapeWorkspace::setup_hotkeys_page(QWidget *parent)
{
	m_hotkeys_page = new HotkeysSettingsPage(parent);
	connect(m_hotkeys_page, &HotkeysSettingsPage::notification_requested, this, &PlayTapeWorkspace::show_banner);
	connect(m_hotkeys_page, &HotkeysSettingsPage::hotkeys_changed, this, [this]() {
		update_hotkey_labels();
		update_window_title();
		update_recent_clip_display();
	});
}

// Application & background runtime (M3-E).
void PlayTapeWorkspace::setup_application_page(QWidget *parent)
{
	m_application_settings_page = new ApplicationSettingsPage(parent);
	connect(m_application_settings_page, &ApplicationSettingsPage::notification_requested, this, &PlayTapeWorkspace::show_banner);
	connect(m_application_settings_page, &ApplicationSettingsPage::ui_mode_changed, this, [](int index) {
		if (index == 1) PlayTapeWorkspace::set_playtape_mode(false);
	});
	connect(m_application_settings_page, &ApplicationSettingsPage::first_run_wizard_requested, this,
		&PlayTapeWorkspace::run_first_run_wizard);
	connect(m_application_settings_page, &ApplicationSettingsPage::studio_visible_changed, this,
		[this](bool) { apply_studio_visibility(); });
}

// Updates & production diagnostics (M4-A).
void PlayTapeWorkspace::setup_diagnostics_page(QWidget *parent)
{
	m_diagnostics_page = new DiagnosticsSettingsPage(parent);
	connect(m_diagnostics_page, &DiagnosticsSettingsPage::notification_requested, this, &PlayTapeWorkspace::show_banner);
}

// Smart Clips: automatic replays (M4-B, experimental opt-in).
void PlayTapeWorkspace::setup_smart_clips_page(QWidget *parent)
{
	m_smart_clips_page = new SmartClipsSettingsPage(parent);
	connect(m_smart_clips_page, &SmartClipsSettingsPage::status_changed, this, &PlayTapeWorkspace::on_smart_clips_status_changed);
}

void PlayTapeWorkspace::on_smart_clips_status_changed(const QString &status, bool enabled)
{
	if (m_clip_library) {
		m_clip_library->set_smart_clips_unlocked(Config::instance().data().smart_clips_experimental_ack);
	}
	if (!m_games_view_page) return;
	m_games_view_page->set_smart_status(
		enabled ? QString("⚡ %1").arg(status) : tr_text("PlayTape.Ws.SmartOff", "⚡ Smart Clips: Wyłączone"),
		"color: #8995A9; font-size: 11px; font-weight: 600;");
}

void PlayTapeWorkspace::show_banner(const QString &text)
{
	show_notification(text);
}

} // namespace playtape::frontend
