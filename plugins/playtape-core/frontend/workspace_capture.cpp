// A++ shell: the capture deck and the Start page. Reads the services that own the capture state,
// hands one snapshot of it to the two presenters and routes their intentions back to the owners.

#include "playtape_workspace.hpp"

#include "frontend/pt_style.hpp"
#include "frontend/capture_deck.hpp"
#include "frontend/encoder_label.hpp"
#include "frontend/game_icon_cache.hpp"
#include "frontend/icon_helper.hpp"
#include "frontend/replay_status_text.hpp"
#include "frontend/views/dashboard_view.hpp"
#include "frontend/workspace_theme.hpp"
#include "tr_text.hpp"
#include "../core/config.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/hotkey_manager.hpp"
#include "../core/recording_diagnostics.hpp"
#include "../core/replay_controller.hpp"
#include "../core/service_manager.hpp"

#include <obs-frontend-api.h>
#include <obs.h>

#include <QClipboard>
#include <QGuiApplication>
#include <QLabel>
#include <QListWidget>
#include <QLocale>
#include <QMainWindow>
#include <QMenu>
#include <QMimeData>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>

namespace playtape::frontend {

namespace {

constexpr qint64 kDiskQueryMs = 30000;

QString clock_text(qint64 seconds)
{
	const auto two = [](qint64 value) { return QString::number(value).rightJustified(2, QLatin1Char('0')); };
	return two(seconds / 3600) + QLatin1Char(':') + two(seconds / 60 % 60) + QLatin1Char(':') + two(seconds % 60);
}

QString data_size(double bytes)
{
	const double mb = bytes / (1024.0 * 1024.0);
	if (mb >= 1024.0) return QLocale().toString(mb / 1024.0, 'f', 1) + QStringLiteral(" GB"); // PT_NO_LOC
	return QLocale().toString(mb, 'f', 0) + QStringLiteral(" MB");                          // PT_NO_LOC
}

// Length and size of the running recording, as OBS reports them.
void fill_recording(CaptureView &view)
{
	view.recording = obs_frontend_recording_active();
	if (!view.recording) return;
	obs_output_t *output = obs_frontend_get_recording_output();
	obs_video_info video = {};
	const bool described = obs_get_video_info(&video) && video.fps_num > 0;
	if (!output || !described) {
		obs_output_release(output);
		return;
	}
	const qint64 frames = obs_output_get_total_frames(output);
	view.recording_time = clock_text(frames * video.fps_den / video.fps_num);
	view.recording_size = data_size(static_cast<double>(obs_output_get_total_bytes(output)));
	view.video = QStringLiteral("%1 · %2×%3 · %4 FPS") // PT_NO_LOC
			     .arg(recording_encoder_label())
			     .arg(video.output_width)
			     .arg(video.output_height)
			     .arg(video.fps_num / video.fps_den);
	obs_output_release(output);
}

void copy_file_to_clipboard(const QString &path)
{
	auto *mime = new QMimeData;
	mime->setUrls({QUrl::fromLocalFile(path)});
	QGuiApplication::clipboard()->setMimeData(mime);
}

QString source_label(GameSource source)
{
	if (source == GameSource::None || source == GameSource::UnknownCandidate) return QString();
	return tr_text(game_source_to_locale_key(source), game_source_to_string(source));
}

// The trouble or the running work, named next to the page title.
QString deck_note(logic::DeckKind kind)
{
	if (kind == logic::DeckKind::Saving) return tr_text("PlayTape.Home.SavingContext", "zapisuję");
	if (kind == logic::DeckKind::SaveFailed) return tr_text("PlayTape.Home.SaveFailedContext", "błąd zapisu");
	if (kind == logic::DeckKind::LowDisk) return tr_text("PlayTape.Home.LowDiskContext", "mało miejsca");
	return QString();
}

} // namespace

void PlayTapeWorkspace::setup_dashboard()
{
	m_dashboard = new DashboardView(this);
	connect(m_dashboard, &DashboardView::play_requested, this, &PlayTapeWorkspace::open_clip_player);
	connect(m_dashboard, &DashboardView::trim_requested, this, &PlayTapeWorkspace::open_clip_editor);
	connect(m_dashboard, &DashboardView::share_requested, this, [this](const QString &path) {
		copy_file_to_clipboard(path);
		show_notification(tr_text("PlayTape.Home.Copied", "Plik klipu jest w schowku — wklej go w czacie."));
	});
	connect(m_dashboard, &DashboardView::library_requested, this, &PlayTapeWorkspace::on_nav_clips_clicked);
	connect(m_dashboard, &DashboardView::games_requested, this, &PlayTapeWorkspace::on_nav_games_discovery_clicked);
	connect(m_dashboard, &DashboardView::short_clip_requested, this, &PlayTapeWorkspace::on_short_clip_clicked);
	connect(m_dashboard, &DashboardView::mark_moment_requested, this, &PlayTapeWorkspace::on_mark_moment_clicked);
	connect(m_dashboard, &DashboardView::mark_game_requested, this, []() {
		ServiceManager::instance().discovery_service().mark_candidate_as_game();
	});
	connect(m_dashboard, &DashboardView::ignore_game_requested, this, [this]() {
		ServiceManager::instance().discovery_service().ignore_candidate();
		update_capture_ui();
	});
	connect(m_dashboard, &DashboardView::hotkey_settings_requested, this, [this]() { open_settings_page(2); });
	connect(m_dashboard, &DashboardView::audio_settings_requested, this, [this]() { open_settings_page(1); });
	connect(m_dashboard, &DashboardView::open_folder_requested, this,
		&PlayTapeWorkspace::on_clips_open_folder_clicked);
}

void PlayTapeWorkspace::open_settings_page(int page)
{
	switch_tab(WorkspaceTab::Settings);
	if (m_settings_nav_list) m_settings_nav_list->setCurrentRow(page);
}

void PlayTapeWorkspace::on_short_clip_clicked()
{
	core::HotkeyManager::instance().trigger_hotkey(core::PlayTapeHotkeyId::SaveShortReplay, true);
}

void PlayTapeWorkspace::on_mark_moment_clicked()
{
	core::HotkeyManager::instance().trigger_hotkey(core::PlayTapeHotkeyId::MarkMoment, true);
	update_capture_ui();
}

void PlayTapeWorkspace::setup_deck()
{
	m_deck = new CaptureDeck(this);
	connect(m_deck, &CaptureDeck::save_requested, this, &PlayTapeWorkspace::on_save_replay_clicked);
	connect(m_deck, &CaptureDeck::record_requested, this, &PlayTapeWorkspace::on_record_toggle_clicked);
	connect(m_deck, &CaptureDeck::buffer_toggle_requested, this, &PlayTapeWorkspace::on_toggle_replay_clicked);
	connect(m_deck, &CaptureDeck::open_folder_requested, this, &PlayTapeWorkspace::on_clips_open_folder_clicked);
	m_deck->set_menu(create_deck_menu());
}

// Overflow menu: quick actions, buffer options and application actions.
QMenu *PlayTapeWorkspace::create_deck_menu()
{
	auto *menu = new QMenu(m_deck);
	menu->setObjectName("PlayTapeDeckMenu");
	const QColor ink = theme_color("@textSecondary@");
	menu->addAction(IconHelper::zap_icon(16, ink), tr_text("PlayTape.Home.ShortClip", "Krótki klip"), this,
			&PlayTapeWorkspace::on_short_clip_clicked);
	menu->addAction(IconHelper::flag_icon(16, ink), tr_text("PlayTape.Hotkeys.MarkMoment", "Oznacz moment"), this,
			&PlayTapeWorkspace::on_mark_moment_clicked);
	menu->addSeparator();
	menu->addAction(IconHelper::power_icon(16, ink),
			tr_text("PlayTape.Ws.MenuToggleBuffer", "Uruchom / zatrzymaj bufor powtórek"), this,
			&PlayTapeWorkspace::on_toggle_replay_clicked);
	menu->addAction(IconHelper::zap_icon(16, ink), tr_text("PlayTape.Ws.MenuAutoReplay", "Przełącz Auto-Replay"),
			this, &PlayTapeWorkspace::on_auto_replay_toggle_clicked);
	menu->addAction(IconHelper::eye_icon(true, 16, ink), tr_text("PlayTape.Ws.MenuPreview", "Przełącz podgląd wideo"),
			this, &PlayTapeWorkspace::on_preview_toggle_clicked);
	menu->addSeparator();
	menu->addAction(IconHelper::folder_icon(16, ink), tr_text("PlayTape.Ws.MenuFolder", "Otwórz folder nagrań"),
			this, &PlayTapeWorkspace::on_clips_open_folder_clicked);
	menu->addAction(IconHelper::settings_icon(16, ink), tr_text("PlayTape.Ws.MenuSettings", "Ustawienia PlayTape"),
			this, &PlayTapeWorkspace::on_nav_settings_clicked);
	menu->addSeparator();
	menu->addAction(tr_text("PlayTape.Ws.MenuAbout", "O programie PlayTape"), this,
			&PlayTapeWorkspace::on_about_playtape_clicked);
	menu->addAction(tr_text("PlayTape.Ws.MenuQuit", "Zakończ PlayTape"), []() {
		if (s_main_window) s_main_window->close();
	});
	return menu;
}

bool PlayTapeWorkspace::disk_is_low()
{
	if (!m_disk_age.isValid() || m_disk_age.elapsed() > kDiskQueryMs) {
		m_free_gb = core::RecordingDiagnosticsService::get_free_disk_space_gb(
			core::RecordingDiagnosticsService::recordings_folder());
		m_disk_age.start();
	}
	const double limit_gb = Config::instance().data().low_disk_warning_mb / 1024.0;
	return m_free_gb > 0.0 && m_free_gb < limit_gb;
}

CaptureView PlayTapeWorkspace::capture_view(ReplayState state)
{
	auto &replay = ServiceManager::instance().replay_controller();
	CaptureView view;
	view.buffering = state == ReplayState::Buffering || state == ReplayState::ExternallyControlled ||
			 state == ReplayState::Saving;
	view.toggle_enabled = state != ReplayState::Preparing && state != ReplayState::Starting &&
			      state != ReplayState::Stopping && state != ReplayState::Saving;
	logic::DeckInputs inputs;
	inputs.buffering = view.buffering;
	inputs.saving = state == ReplayState::Saving;
	inputs.save_failed = replay.save_operation_state() == ReplaySaveOperationState::Failed;
	inputs.auto_replay = replay.is_auto_replay_enabled();
	inputs.low_disk = disk_is_low();
	view.kind = logic::deck_kind(inputs);
	view.free_space = data_size(m_free_gb * 1024.0 * 1024.0 * 1024.0);
	view.save_hotkey = hotkey_text(core::PlayTapeHotkeyId::SaveReplay);
	view.buffer_seconds = Config::instance().data().replay_buffer_seconds;
	view.mark_ages = replay.mark_ages_seconds();
	const auto session = ServiceManager::instance().discovery_service().current_session();
	if (session.has_active_game()) {
		view.game = QString::fromStdString(session.identity.game_name.empty() ? session.identity.exe_name
										       : session.identity.game_name);
	}
	fill_recording(view);
	return view;
}

SessionInfo PlayTapeWorkspace::session_info(const CaptureView &view)
{
	auto &discovery = ServiceManager::instance().discovery_service();
	const auto session = discovery.current_session();
	SessionInfo info;
	info.active = session.has_active_game();
	info.auto_replay = ServiceManager::instance().replay_controller().is_auto_replay_enabled();
	info.short_hotkey = hotkey_text(core::PlayTapeHotkeyId::SaveShortReplay);
	info.mark_hotkey = hotkey_text(core::PlayTapeHotkeyId::MarkMoment);
	info.short_seconds = Config::instance().data().short_clip_seconds;
	if (!info.active) {
		const auto unknown = discovery.pending_unknown_game();
		info.candidate = QString::fromStdString(unknown.window_title.empty() ? unknown.exe_name
										       : unknown.window_title);
		info.candidate_exe = QString::fromStdString(unknown.exe_name);
		return info;
	}
	info.game = view.game;
	info.exe = QString::fromStdString(session.identity.exe_name);
	info.source = source_label(session.identity.source);
	info.seconds = session.duration_seconds();
	if (game_icon_path(info.game).isEmpty()) {
		remember_game_icon(info.game, QString::fromStdWString(session.identity.exe_path));
	}
	info.icon_path = game_icon_path(info.game);
	return info;
}

// Hands one state to both presenters and keeps the title bar in step.
void PlayTapeWorkspace::present_capture(const CaptureView &view, const SessionInfo &session)
{
	if (!m_deck) return;
	const bool disk_just_filled = view.kind == logic::DeckKind::LowDisk && m_deck_kind != logic::DeckKind::LowDisk;
	m_deck_kind = view.kind;
	m_recording = view.recording;
	m_game_name = session.active ? session.game : QString();
	m_deck->set_view(view);
	m_dashboard->set_state(session, view);
	update_title_context();
	if (!disk_just_filled) return;
	const QString text = tr_text("PlayTape.Home.LowDiskTitle", "Mało miejsca na dysku nagrań") + '\n' +
			     tr_text("PlayTape.Home.LowDiskDetail", "Wolne %1. Zwolnij miejsce lub zmień folder.")
				     .arg(view.free_space);
	show_notification(text, true, tr_text("PlayTape.Ws.OpenFolder", "Otwórz folder"),
			  [this]() { on_clips_open_folder_clicked(); });
	set_banner_link(tr_text("PlayTape.Home.ChangeFolder", "Zmień folder"), [this]() {
		switch_tab(WorkspaceTab::Settings);
		m_settings_nav_list->setCurrentRow(0);
	});
	m_notification_timer->stop(); // stays until dismissed: the disk does not empty by itself
	set_pt_class(m_notification_banner, "ptBannerBusy"); // a warning, not a failure
	set_pt_class(m_notification_label, "ptBannerBusyText");
	m_notification_icon->setPixmap(IconHelper::alert_icon(18, theme_color("@warning@")).pixmap(18, 18));
}

void PlayTapeWorkspace::update_capture_ui()
{
	if (m_is_fixture_mode || !m_deck) return;
	const CaptureView view = capture_view(m_shown_replay_state);
	present_capture(view, session_info(view));
}

// The muted line after the page name: what PlayTape is doing right now.
void PlayTapeWorkspace::update_title_context()
{
	QString context = m_game_name;
	if (context.isEmpty()) {
		context = m_dashboard->has_clips() ? tr_text("PlayTape.Header.StatusReady", "Czeka na grę")
						   : tr_text("PlayTape.Home.EmptyContext", "Pusta biblioteka");
	}
	const QString note = m_recording ? tr_text("PlayTape.Home.RecordingContext", "nagrywanie") : deck_note(m_deck_kind);
	if (!note.isEmpty()) context += QString::fromUtf8(" · ") + note;
	const bool home = m_view_stack && m_view_stack->currentIndex() == static_cast<int>(WorkspaceTab::Home);
	m_header_context->setText(home ? context : QString());
}

// The deck is full only on the pages about capturing, and only when the window has the room.
void PlayTapeWorkspace::fit_deck()
{
	if (!m_deck || !m_view_stack) return;
	const auto tab = static_cast<WorkspaceTab>(m_view_stack->currentIndex());
	const bool page_allows = tab == WorkspaceTab::Home || tab == WorkspaceTab::Clips || tab == WorkspaceTab::Games;
	const bool compact = logic::deck_is_compact(width(), page_allows);
	if (compact != m_deck->is_compact()) m_deck->set_compact(compact);
}

} // namespace playtape::frontend
