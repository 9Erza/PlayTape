// ReplayController: OBS frontend events, game session changes, the stop grace period and the save
// watchdog. The decisions live in replay_decisions.cpp.
#include "replay_controller.hpp"
#include "replay_decisions.hpp"
#include "core_text.hpp"
#include "config.hpp"
#include "diagnostics_service.hpp"
#include "game_discovery_service.hpp"
#include "logger.hpp"
#include "main_thread.hpp"
#include "path_utils.hpp"

#include <util/bmem.h>

#include <chrono>
#include <ctime>
#include <filesystem>

namespace fs = std::filesystem;

namespace playtape {

namespace {

std::string local_timestamp_now()
{
	const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
	std::tm timeinfo{};
#if defined(_WIN32)
	localtime_s(&timeinfo, &now);
#else
	localtime_r(&now, &timeinfo);
#endif
	char buffer[64];
	strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &timeinfo);
	return buffer;
}

// The last replay path OBS reports (UTF-8), or "" when there is none.
std::string last_replay_path_from_obs()
{
	char *raw = obs_frontend_get_last_replay();
	if (!raw) {
		return {};
	}
	std::string path = raw;
	bfree(raw);
	return path;
}

} // namespace

// Work that must run without the controller mutex: it inspects OBS and takes the lock itself.
void ReplayController::prepare_frontend_event(enum obs_frontend_event event)
{
	switch (event) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
	case OBS_FRONTEND_EVENT_PROFILE_CHANGED:
		refresh_obs_configuration();
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		check_current_scene_capture_source();
		break;
	default:
		break;
	}
}

void ReplayController::on_buffer_starting_locked(FrontendEffects &fx)
{
	if (state_ != ReplayState::Starting) {
		set_state(ReplayState::Starting);
		fx.notify = true;
	}
}

void ReplayController::on_buffer_started_locked(FrontendEffects &fx)
{
	ownership_ = ownership_for_started_buffer(pending_playtape_start_.load(), pending_playtape_manual_start_.load());
	pending_playtape_start_.store(false);
	pending_playtape_manual_start_.store(false);

	set_state(ownership_ == ReplayOwnership::ExternalOrUser ? ReplayState::ExternallyControlled
								  : ReplayState::Buffering);
	diagnostics_.clear_errors();
	Logger::info("OBS event: REPLAY_BUFFER_STARTED. Ownership: " + std::string(replay_ownership_to_string(ownership_)));
	fx.notify = true;
}

void ReplayController::on_buffer_saving_locked(FrontendEffects &fx)
{
	save_requested_.store(true);
	save_op_state_ = ReplaySaveOperationState::Saving;
	set_state(ReplayState::Saving);
	fx.notify = true;
}

// Remembers the file OBS just wrote (path, size, time) for the "last clip" views.
void ReplayController::record_saved_clip_locked()
{
	if (test_mode_) {
		return;
	}
	const std::string path = last_replay_path_from_obs();
	if (path.empty()) {
		return;
	}
	last_saved_clip_.path = path;
	try {
		// L-12: the OBS path is UTF-8; fs::path(std::string) would use the ANSI code page.
		const fs::path saved_path = core::to_path(path);
		if (fs::exists(saved_path)) {
			last_saved_clip_.file_size_bytes = fs::file_size(saved_path);
			last_saved_clip_.exists = true;
		}
	} catch (...) {
		last_saved_clip_.exists = false;
	}
	last_saved_clip_.timestamp_str = local_timestamp_now();
	Logger::info("OBS event: REPLAY_BUFFER_SAVED -> " + last_saved_clip_.path + " (" +
		     std::to_string(last_saved_clip_.file_size_bytes) + " bytes)");
}

// A stop requested during a save runs once the save is over.
void ReplayController::release_deferred_stop_locked(FrontendEffects &fx)
{
	if (!deferred_stop_queued_) {
		return;
	}
	deferred_stop_queued_ = false;
	fx.stop_forced = deferred_stop_user_forced_;
	fx.perform_stop = true;
}

void ReplayController::on_buffer_saved_locked(FrontendEffects &fx)
{
	save_requested_.store(false);
	save_op_state_ = ReplaySaveOperationState::Saved;
	record_saved_clip_locked();

	// Leave Saving first: stop_replay() re-queues the stop while state_ is Saving, so a deferred
	// stop would otherwise never run.
	set_state(state_after_save(ownership_));
	if (deferred_stop_queued_) {
		Logger::info("Processing deferred stop command after save completed.");
	}
	release_deferred_stop_locked(fx);
	fx.notify = true;
}

void ReplayController::on_buffer_stopping_locked(FrontendEffects &fx)
{
	set_state(ReplayState::Stopping);
	fx.notify = true;
}

// R-06: a settings restart waits for the stop; then the settings are applied and the buffer may restart.
void ReplayController::take_pending_restart_locked(FrontendEffects &fx)
{
	if (!restart_pending_) {
		return;
	}
	restart_pending_ = false;
	fx.restart_apply = std::move(restart_apply_);
	restart_apply_ = nullptr;
	fx.restart_owner = restart_ownership_;
	restart_ownership_ = ReplayOwnership::None;
	fx.restart_start_after = restart_should_start(fx.restart_owner, last_session_state_);
	fx.perform_restart = true;
	Logger::info("Replay buffer stopped for settings restart; applying settings" +
		     std::string(fx.restart_start_after ? " and restarting the buffer." : " without restarting."));
}

void ReplayController::on_buffer_stopped_locked(FrontendEffects &fx)
{
	ownership_ = ReplayOwnership::None;
	bookmarks_.clear(); // marks point into the footage that just went away
	pending_playtape_start_.store(false);
	pending_playtape_manual_start_.store(false);
	deferred_stop_queued_ = false;
	save_requested_.store(false);
	save_op_state_ = ReplaySaveOperationState::Idle;

	set_state(resting_state(is_auto_replay_enabled()));
	Logger::info("OBS event: REPLAY_BUFFER_STOPPED.");
	if (deferred_buffer_length_ > 0) {
		Logger::info("Applying deferred Replay Buffer duration: " + std::to_string(deferred_buffer_length_) + "s.");
		const uint32_t pending = deferred_buffer_length_;
		deferred_buffer_length_ = 0;
		write_buffer_length_to_obs(pending);
	}
	take_pending_restart_locked(fx);
	fx.notify = true;
}

void ReplayController::on_loading_finished_locked(FrontendEffects &fx)
{
	if (!test_mode_ && obs_frontend_replay_buffer_active()) {
		ownership_ = ReplayOwnership::ExternalOrUser;
		set_state(ReplayState::ExternallyControlled);
	} else if (is_auto_replay_enabled()) {
		fx.check_game_session = true;
	}
	fx.notify = true;
}

// Profile or scene collection changed: the inspection ran in prepare_frontend_event().
void ReplayController::on_frontend_refreshed_locked(FrontendEffects &fx)
{
	fx.notify = true;
}

void ReplayController::on_frontend_exit_locked(FrontendEffects &)
{
	cancel_scheduled_stop();
	ownership_ = ReplayOwnership::None;
	restart_pending_ = false;
	restart_apply_ = nullptr;
	restart_ownership_ = ReplayOwnership::None;
	set_state(ReplayState::Disabled);
}

void ReplayController::apply_frontend_event_locked(enum obs_frontend_event event, FrontendEffects &fx)
{
	struct Handler {
		enum obs_frontend_event event;
		void (ReplayController::*handle)(FrontendEffects &);
	};
	static const Handler kHandlers[] = {
		{OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTING, &ReplayController::on_buffer_starting_locked},
		{OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED, &ReplayController::on_buffer_started_locked},
		{OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING, &ReplayController::on_buffer_saving_locked},
		{OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED, &ReplayController::on_buffer_saved_locked},
		{OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPING, &ReplayController::on_buffer_stopping_locked},
		{OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED, &ReplayController::on_buffer_stopped_locked},
		{OBS_FRONTEND_EVENT_FINISHED_LOADING, &ReplayController::on_loading_finished_locked},
		{OBS_FRONTEND_EVENT_PROFILE_CHANGED, &ReplayController::on_frontend_refreshed_locked},
		{OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED, &ReplayController::on_frontend_refreshed_locked},
		{OBS_FRONTEND_EVENT_EXIT, &ReplayController::on_frontend_exit_locked},
	};
	for (const Handler &handler : kHandlers) {
		if (handler.event == event) {
			(this->*handler.handle)(fx);
			return;
		}
	}
}

// Applies the pending settings (R-06) and restarts the buffer when the restart asked for it.
void ReplayController::run_settings_restart(const FrontendEffects &fx)
{
	if (fx.restart_apply) {
		fx.restart_apply();
	}
	if (!test_mode_) {
		reset_video_and_outputs();
	}
	if (fx.restart_start_after) {
		start_replay(fx.restart_owner);
	}
}

// OBS finished loading with auto replay on: a game may already be in front.
void ReplayController::start_for_game_in_front()
{
	const auto sess = GameDiscoveryService::instance().current_session();
	if (sess.has_active_game() && sess.state == GameSessionState::GameRunningForeground) {
		handle_game_session_changed(sess);
	}
}

// What follows the state change, outside the mutex: stop, settings restart, game check, listeners.
void ReplayController::run_frontend_effects(const FrontendEffects &fx)
{
	if (fx.perform_stop) {
		stop_replay(fx.stop_forced);
	}
	if (fx.perform_restart) {
		run_settings_restart(fx);
	}
	if (fx.check_game_session) {
		start_for_game_in_front();
	}
	if (fx.notify) {
		notify_listeners();
	}
}

void ReplayController::handle_frontend_event(enum obs_frontend_event event)
{
	prepare_frontend_event(event);
	FrontendEffects fx;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		apply_frontend_event_locked(event, fx);
	}
	run_frontend_effects(fx);
}

void ReplayController::on_game_foreground(const GameSessionInfo &session)
{
	cancel_scheduled_stop();
	if (!is_auto_replay_enabled()) {
		return;
	}
	if (user_interrupted_session_) {
		Logger::debug("Manual override: user previously stopped buffer during this session. Auto-start withheld.");
		return;
	}
	if (!is_active_or_starting(state_)) {
		Logger::info("GameDiscovery event: GameRunningForeground ('" + session.identity.game_name +
			     "'). Auto-starting Replay Buffer...");
		start_replay(ReplayOwnership::PlayTapeAuto);
	}
}

void ReplayController::on_game_exited()
{
	GameExitInput input;
	input.state = state_;
	input.ownership = ownership_;
	input.auto_start_pending = pending_playtape_start_.load() && !pending_playtape_manual_start_.load();
	input.auto_save_on_exit = Config::instance().data().auto_save_on_game_exit;
	input.grace_seconds = Config::instance().data().replay_grace_period_seconds;
	const GameExitPlan plan = plan_game_exit(input);

	if (plan.save_first) {
		// The stop below is queued by stop_replay() while Saving and runs after REPLAY_BUFFER_SAVED.
		Logger::info("Game session ended. Auto-saving replay before stopping (auto_save_on_game_exit).");
		RequestSaveReplay("game_exit");
	}
	switch (plan.stop) {
	case ExitStop::AfterGrace:
		schedule_stop_grace_period(input.grace_seconds);
		break;
	case ExitStop::Immediate:
		Logger::info("Game session ended. Stopping auto Replay Buffer (grace period: 0s)...");
		stop_replay(false);
		break;
	case ExitStop::None:
		if (plan.buffer_active) {
			Logger::info("Game session ended, but buffer is externally controlled. Leaving active.");
		}
		break;
	}
	user_interrupted_session_ = false;
}

void ReplayController::handle_game_session_changed(const GameSessionInfo &session)
{
	PT_ASSERT_MAIN_THREAD();
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		last_session_state_ = session.state;
	}
	switch (session.state) {
	case GameSessionState::GameRunningForeground:
		on_game_foreground(session);
		break;
	case GameSessionState::GameRunningBackground:
		cancel_scheduled_stop();
		Logger::debug("GameDiscovery event: GameRunningBackground. Active buffer retained during Alt+Tab.");
		break;
	case GameSessionState::GameExited:
		on_game_exited();
		break;
	default:
		break;
	}
}

void ReplayController::schedule_stop_grace_period(uint32_t seconds)
{
	cancel_scheduled_stop();

	uint64_t current_session = ++stop_session_counter_;
	scheduled_stop_active_.store(true);

	Logger::info("Scheduling Replay Buffer stop in " + std::to_string(seconds) + " seconds (grace period)...");

	// R-04: main-thread timer instead of a sleeping worker thread
	core::post_to_main_delayed(static_cast<int>(seconds) * 1000,
				   [this, current_session]() { on_grace_period_expired(current_session); });
}

void ReplayController::cancel_scheduled_stop()
{
	if (scheduled_stop_active_.load()) {
		scheduled_stop_active_.store(false);
		++stop_session_counter_;
		Logger::info("Cancelling scheduled Replay Buffer stop (game refocused or new game started).");
	}
}

void ReplayController::on_grace_period_expired(uint64_t session_id)
{
	if (scheduled_stop_active_.load() && stop_session_counter_.load() == session_id) {
		scheduled_stop_active_.store(false);
		Logger::info("Grace period expired. Stopping auto Replay Buffer.");
		stop_replay(false);
	}
}

void ReplayController::inject_obs_event(enum obs_frontend_event event)
{
	handle_frontend_event(event);
}

uint64_t ReplayController::save_generation() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return save_generation_;
}

// Save watchdog (audit R-2): OBS never reported SAVED; leave the Saving state and tell the user.
void ReplayController::on_save_timeout(uint64_t generation)
{
	FrontendEffects fx;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		const bool pending = save_op_state_ == ReplaySaveOperationState::SaveRequested ||
				     save_op_state_ == ReplaySaveOperationState::Saving;
		if (!pending || generation != save_generation_) {
			return; // Save completed (or a newer save is in flight): nothing to recover.
		}

		Logger::warning("Replay save watchdog: no REPLAY_BUFFER_SAVED within " +
				std::to_string(kSaveTimeoutMs / 1000) + "s, recovering.");
		save_requested_.store(false);
		save_op_state_ = ReplaySaveOperationState::Failed;
		diagnostics_.last_error = core::core_text("PlayTape.Replay.ErrTimeout", "Zapis powtórki nie został potwierdzony przez OBS (przekroczono czas). Spróbuj ponownie.");
		core::DiagnosticsService::instance().warning("replay", "save_timeout", diagnostics_.last_error);

		set_state(state_after_save(ownership_));
		release_deferred_stop_locked(fx);
	}
	notify_listeners();
	report_save_error();
	if (fx.perform_stop) {
		stop_replay(fx.stop_forced);
	}
}

} // namespace playtape
