// A-01: header / games-view status pills (game, capture, replay buffer), moved out of
// playtape_workspace.cpp. The functions only translate service state into widget state.

#include "playtape_workspace.hpp"
#include "frontend/replay_status_text.hpp"
#include "icon_helper.hpp"
#include "pt_style.hpp"
#include "tr_text.hpp"
#include "views/games_view.hpp"
#include "views/studio_view.hpp"
#include "../core/config.hpp"
#include "../core/game_discovery_service.hpp"
#include "../core/game_profile_manager.hpp"
#include "../core/game_session.hpp"
#include "../core/hotkey_manager.hpp"
#include "../core/replay_controller.hpp"
#include "../core/service_manager.hpp"

#include "../core/capture_state_manager.hpp"

#include <obs-frontend-api.h>

#include <QLabel>
#include <QPushButton>
#include <QString>
#include <algorithm>
#include <vector>

namespace playtape::frontend {

namespace {

// AP-02: pill tones come from QSS classes (PlayTapePill*), applied via set_pt_class().

struct CapturePill {
	QString text;
	const char *cls;
};

// " [1920x1080]" while the size is known.
QString size_suffix(const core::CaptureStatus &status)
{
	if (status.width == 0) return QString();
	return QString(" [%1x%2]").arg(status.width).arg(status.height);
}

CapturePill capture_pill(const core::CaptureStatus &status)
{
	switch (status.state) {
	case core::CaptureState::Capturing:
		return {QString("●  %1%2")
				.arg(tr_text("PlayTape.CaptureState.Capturing", "Obraz: Aktywny"))
				.arg(size_suffix(status)),
			"PlayTapePill PlayTapePillGreen"};
	case core::CaptureState::Preparing:
		return {QString("◌  %1").arg(tr_text("PlayTape.CaptureState.Preparing", "Obraz: Łączenie...")), "PlayTapePill PlayTapePillAmber"};
	case core::CaptureState::TemporarilyUnavailable:
		return {QString("◌  %1").arg(
				tr_text("PlayTape.CaptureState.TemporarilyUnavailable", "Obraz: W tle (Alt+Tab)")),
			"PlayTapePill PlayTapePillAmber"};
	case core::CaptureState::CaptureFailed:
		return {QString("✕  %1").arg(tr_text("PlayTape.CaptureState.CaptureFailed", "Obraz: Błąd")), "PlayTapePill PlayTapePillRed"};
	case core::CaptureState::Stopped:
	case core::CaptureState::NotDetected:
	default:
		return {QString("○  %1").arg(tr_text("PlayTape.CaptureState.NotDetected", "Obraz: Oczekiwanie")), "PlayTapePill"};
	}
}

bool source_has_size(obs_source_t *src)
{
	if (!src) return false;
	return obs_source_get_width(src) > 0 && obs_source_get_height(src) > 0;
}

bool item_shows_video(obs_sceneitem_t *item)
{
	if (!item) return false;
	return obs_sceneitem_visible(item) && source_has_size(obs_sceneitem_get_source(item));
}

bool has_visible_video_source(const std::vector<obs_sceneitem_t *> &items)
{
	return std::any_of(items.begin(), items.end(), item_shows_video);
}

bool status_shows_video(const core::CaptureStatus &status)
{
	if (status.state == core::CaptureState::Capturing) return true;
	if (status.has_active_frames) return true;
	return status.is_hooked && status.width > 0 && status.height > 0;
}

// P1: the canvas "waiting" hint hides while frames arrive or any visible source has a size.
bool has_active_video(const core::CaptureStatus &status, const std::vector<obs_sceneitem_t *> &items)
{
	return status_shows_video(status) || has_visible_video_source(items);
}

enum class ToggleLook { Stop, Start, Unchanged };

// What the replay pill and buttons show for one state.
struct ReplayView {
	const char *glyph;
	const char *cls;
	bool save_enabled;
	bool toggle_enabled;
	ToggleLook toggle;
};

ReplayView replay_view(ReplayState state)
{
	const bool running = state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
	if (running) return {"●  ", "PlayTapePill PlayTapePillIndigo", true, true, ToggleLook::Stop};
	if (state == ReplayState::Saving) return {"●  ", "PlayTapePill PlayTapePillAmber", false, false, ToggleLook::Unchanged};
	return {"○  ", "PlayTapePill", false, true, ToggleLook::Start};
}

// The OBS buffer stopped behind our back: report Idle/Disabled instead of a stale Buffering.
ReplayState without_stale_buffering(ReplayState state, bool fixture_mode, ReplayController &replay)
{
	if (state != ReplayState::Buffering && state != ReplayState::ExternallyControlled) return state;
	if (fixture_mode || replay.is_test_mode()) return state;
	if (obs_frontend_replay_buffer_active()) return state;
	return replay.is_auto_replay_enabled() ? ReplayState::Idle : ReplayState::Disabled;
}

} // namespace

void PlayTapeWorkspace::set_game_pill(bool active, const QString &title)
{
	m_game_status_pill->setVisible(active && !m_compact_header); // AP-08a: hidden in the compact header
	m_game_status_pill->setText(active ? "●  " + title : "○  " + tr_text("PlayTape.Header.NoGame", "Brak aktywnej gry"));
	m_game_status_pill->setToolTip(active ? title : QString());
	set_pt_class(m_game_status_pill, active ? "PlayTapePill PlayTapePillIndigo" : "PlayTapePill");
}

void PlayTapeWorkspace::update_game_pill(const GameSessionInfo &session)
{
	set_game_pill(session.has_active_game(),
		      QString::fromStdString(session.identity.game_name.empty() ? session.identity.exe_name
										 : session.identity.game_name));
}

// The games page offers an unrecognised foreground game only while no known game runs.
void PlayTapeWorkspace::update_games_page_session(const GameSessionInfo &session)
{
	if (!m_games_view_page) return;
	m_games_view_page->set_session(session, ServiceManager::instance().profile_manager().active_profile());
	const auto unknown = ServiceManager::instance().discovery_service().pending_unknown_game();
	if (session.has_active_game() || unknown.exe_name.empty()) {
		m_games_view_page->set_candidate(QString(), QString());
		return;
	}
	m_games_view_page->set_candidate(
		QString::fromStdString(unknown.window_title.empty() ? unknown.exe_name : unknown.window_title),
		QString::fromStdString(unknown.exe_name));
}

void PlayTapeWorkspace::update_game_status_ui()
{
	const auto session = ServiceManager::instance().discovery_service().current_session();
	update_game_pill(session);
	update_games_page_session(session);
	update_window_title();
}

void PlayTapeWorkspace::update_capture_status_ui()
{
	const auto cap_status = ServiceManager::instance().capture_manager().status();
	const auto active_profile = ServiceManager::instance().profile_manager().active_profile();

	if (m_capture_status_pill) {
		const CapturePill pill = capture_pill(cap_status);
		m_capture_status_pill->setText(pill.text);
		set_pt_class(m_capture_status_pill, pill.cls);
		m_capture_status_pill->setToolTip(QString::fromStdString(cap_status.diagnostic_message));
	}
	if (m_games_view_page) {
		m_games_view_page->set_capture_status(cap_status, active_profile);
	}
	if (m_studio_view) {
		m_studio_view->set_canvas_hint_visible(!has_active_video(cap_status, m_current_scene_items));
		const bool pinned = active_profile.is_pinned;
		m_studio_view->set_profile_pin(pinned, pinned ? tr_text("PlayTape.Profile.Pinned", "Przypięty")
							      : tr_text("PlayTape.Profile.Pin", "Przypnij profil"));
	}
}

void PlayTapeWorkspace::update_replay_status_ui()
{
	auto &replay = ServiceManager::instance().replay_controller();
	apply_replay_state_ui(without_stale_buffering(replay.state(), m_is_fixture_mode, replay));
}

// Pill and buttons for one replay state; the toggle button is optional (not in every layout).
void PlayTapeWorkspace::apply_replay_pill(ReplayState state)
{
	const ReplayView view = replay_view(state);
	m_replay_status_pill->setText(view.glyph + replay_activity_title(state));
	m_replay_status_pill->setToolTip(m_replay_status_pill->text()); // AP-08a: full text when compact-clipped
	set_pt_class(m_replay_status_pill, view.cls);
	m_save_replay_btn->setEnabled(view.save_enabled);
	if (!m_toggle_replay_btn) return;
	m_toggle_replay_btn->setEnabled(view.toggle_enabled);
	if (view.toggle == ToggleLook::Stop) {
		m_toggle_replay_btn->setText(tr_text("PlayTape.Games.StopReplay", "Zatrzymaj Replay"));
		m_toggle_replay_btn->setIcon(IconHelper::stop_icon(14, QColor("#FFA5B0")));
		set_pt_class(m_toggle_replay_btn, "PlayTapeDangerBtn");
	} else if (view.toggle == ToggleLook::Start) {
		m_toggle_replay_btn->setText(tr_text("PlayTape.Games.StartReplay", "Uruchom Replay"));
		m_toggle_replay_btn->setIcon(IconHelper::play_icon(14, QColor("#B79CFF")));
		set_pt_class(m_toggle_replay_btn, "PlayTapeSecondaryBtn");
	}
}

void PlayTapeWorkspace::apply_replay_state_ui(ReplayState state)
{
	apply_replay_pill(state);
	if (m_games_view_page) {
		m_games_view_page->set_replay_state(state, Config::instance().data().replay_buffer_seconds);
	}
	m_auto_replay_toggle_btn->setChecked(ServiceManager::instance().replay_controller().is_auto_replay_enabled());
	m_preview_toggle_btn->setChecked(Config::instance().data().preview_enabled);
	update_window_title();
}

void PlayTapeWorkspace::update_record_button_state()
{
	if (!m_record_toggle_btn) return;
	const bool active = obs_frontend_recording_active();
	const QString label = active ? tr_text("PlayTape.Header.StopRecording", "Zatrzymaj nagrywanie")
								   : tr_text("PlayTape.Header.Record", "Nagrywaj");
	m_record_toggle_btn->setText(label);
	m_record_toggle_btn->setToolTip(label);
	m_record_toggle_btn->setIcon(active ? IconHelper::stop_icon(14, QColor("#FFFFFF"))
									   : IconHelper::play_icon(14, QColor("#B79CFF")));
	set_pt_class(m_record_toggle_btn, active ? "PlayTapeDangerBtn" : "PlayTapeSecondaryBtn");
}

// UI-02 / M4-F.2: the same widgets as the live updates, fed from an injected state (--ui-tour fixtures).
void PlayTapeWorkspace::apply_ui_state_snapshot(const UiStateSnapshot &snapshot)
{
	set_game_pill(snapshot.active_game, snapshot.game_title);

	core::CaptureStatus capture;
	capture.state = snapshot.capture_state;
	const CapturePill pill = capture_pill(capture);
	if (m_capture_status_pill) {
		m_capture_status_pill->setText(pill.text);
		set_pt_class(m_capture_status_pill, pill.cls);
	}

	if (m_games_view_page) m_games_view_page->apply_snapshot(snapshot);
	apply_replay_state_ui(snapshot.replay_state); // header pill and buttons follow the injected state

	const QString hotkey = QString::fromStdString(
		core::HotkeyManager::instance().get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay));
	if (m_header_hotkey_badge) m_header_hotkey_badge->setText(hotkey);
	if (m_save_replay_btn) {
		m_save_replay_btn->setText(hotkey.isEmpty()
						   ? QString(tr_text("PlayTape.Tray.Save", "Zapisz powtórkę"))
						   : QString(tr_text("PlayTape.Tray.SaveKey", "Zapisz powtórkę (%1)")).arg(hotkey));
	}
	update_window_title();
}

} // namespace playtape::frontend
