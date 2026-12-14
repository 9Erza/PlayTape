// A-01: header / games-view status pills (game, capture, replay buffer), moved out of
// playtape_workspace.cpp. The functions only translate service state into widget state.

#include "playtape_workspace.hpp"
#include "frontend/replay_status_text.hpp"
#include "pt_style.hpp"
#include "tr_text.hpp"
#include "views/games_view.hpp"
#include "views/dashboard_view.hpp"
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

// The OBS buffer stopped behind our back: report Idle/Disabled instead of a stale Buffering.
ReplayState without_stale_buffering(ReplayState state, bool fixture_mode, ReplayController &replay)
{
	if (state != ReplayState::Buffering && state != ReplayState::ExternallyControlled) return state;
	if (fixture_mode || replay.is_test_mode()) return state;
	if (obs_frontend_replay_buffer_active()) return state;
	return replay.is_auto_replay_enabled() ? ReplayState::Idle : ReplayState::Disabled;
}

} // namespace

void PlayTapeWorkspace::update_games_page_session(const GameSessionInfo &session)
{
	if (!m_games_view_page) return;
	m_games_view_page->set_session(session, ServiceManager::instance().profile_manager().active_profile());
}

void PlayTapeWorkspace::update_game_status_ui()
{
	const auto session = ServiceManager::instance().discovery_service().current_session();
	update_games_page_session(session);
	update_capture_ui();
	update_window_title();
}

void PlayTapeWorkspace::update_capture_status_ui()
{
	const auto cap_status = ServiceManager::instance().capture_manager().status();
	const auto active_profile = ServiceManager::instance().profile_manager().active_profile();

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

void PlayTapeWorkspace::apply_replay_state_ui(ReplayState state)
{
	m_shown_replay_state = state;
	if (m_games_view_page) {
		m_games_view_page->set_replay_state(state, Config::instance().data().replay_buffer_seconds);
	}
	m_auto_replay_toggle_btn->setChecked(ServiceManager::instance().replay_controller().is_auto_replay_enabled());
	m_preview_toggle_btn->setChecked(Config::instance().data().preview_enabled);
	update_capture_ui();
	update_window_title();
}

// UI-02 / M4-F.2: the same widgets as the live updates, fed from an injected state (--ui-tour fixtures).
void PlayTapeWorkspace::apply_ui_state_snapshot(const UiStateSnapshot &snapshot)
{
	if (m_games_view_page) m_games_view_page->apply_snapshot(snapshot);
	apply_replay_state_ui(snapshot.replay_state);

	CaptureView view;
	view.buffering = snapshot.replay_state == ReplayState::Buffering || snapshot.replay_state == ReplayState::Saving;
	logic::DeckInputs inputs;
	inputs.buffering = view.buffering;
	inputs.saving = snapshot.replay_state == ReplayState::Saving;
	inputs.save_failed = snapshot.save_failed;
	inputs.auto_replay = snapshot.auto_replay;
	inputs.low_disk = !snapshot.free_space.isEmpty();
	view.kind = logic::deck_kind(inputs);
	view.free_space = snapshot.free_space;
	view.recording = !snapshot.recording_time.isEmpty();
	view.recording_time = snapshot.recording_time;
	view.recording_size = snapshot.recording_size;
	view.video = snapshot.video;
	view.game = snapshot.active_game ? snapshot.game_title : QString();
	view.save_hotkey = hotkey_text(core::PlayTapeHotkeyId::SaveReplay);
	view.buffer_seconds = Config::instance().data().replay_buffer_seconds;
	view.mark_ages = snapshot.mark_ages;

	SessionInfo session;
	session.active = snapshot.active_game;
	session.game = view.game;
	session.exe = snapshot.game_exe;
	session.source = snapshot.game_source;
	session.icon_path = snapshot.game_icon;
	session.seconds = snapshot.session_seconds;
	session.auto_replay = snapshot.auto_replay;
	session.short_hotkey = hotkey_text(core::PlayTapeHotkeyId::SaveShortReplay);
	session.mark_hotkey = hotkey_text(core::PlayTapeHotkeyId::MarkMoment);
	session.short_seconds = Config::instance().data().short_clip_seconds;
	present_capture(view, session);
	update_window_title();
}

} // namespace playtape::frontend
