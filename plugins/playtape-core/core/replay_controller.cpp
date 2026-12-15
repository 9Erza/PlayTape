#include "replay_controller.hpp"
#include "replay_decisions.hpp"
#include "core_text.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "encoder_manager.hpp"
#include "game_discovery_service.hpp"
#include "diagnostics_service.hpp"
#include "recording_diagnostics.hpp"
#include "main_thread.hpp"
#include "notification_manager.hpp"
#include "frontend/obs_frontend_gateway.hpp"

#include <QCoreApplication>
#include <QMetaObject>
#include <QTimer>

#include <chrono>
#include <exception>

namespace playtape {

namespace {

std::string operation_id(const char *prefix)
{
	const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count();
	return std::string(prefix) + std::to_string(ms);
}

int64_t wall_clock_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
		.count();
}

double free_recordings_disk_gb()
{
	std::string rec_path = Config::instance().data().recordings_path;
	if (rec_path.empty()) rec_path = ".";
	return core::RecordingDiagnosticsService::get_free_disk_space_gb(rec_path);
}

} // namespace


ReplayController &ReplayController::instance()
{
	static ReplayController s_instance;
	return s_instance;
}

ReplayController::ReplayController()
{
}

ReplayController::~ReplayController()
{
	shutdown();
}

bool ReplayController::initialize()
{
	if (initialized_.load()) {
		Logger::warning("ReplayController already initialized.");
		return true;
	}

	Logger::info("Initializing PlayTape ReplayController (M1-C Smart Replay)...");

	// Initial state evaluation (full output inspection occurs upon OBS_FRONTEND_EVENT_FINISHED_LOADING)
	if (Config::instance().data().auto_replay_buffer) {
		state_ = ReplayState::Idle;
	} else {
		state_ = ReplayState::Disabled;
	}

	// Register listener with GameDiscoveryService
	GameDiscoveryService::instance().add_session_listener(this, [this](const GameSessionInfo &session) {
		handle_game_session_changed(session);
	});

	// Register listener with ObsFrontendGateway
	frontend::ObsFrontendGateway::instance().add_listener([this](enum obs_frontend_event event, const frontend::ObsStatusSnapshot &) {
		handle_frontend_event(event);
	});

	initialized_.store(true);
	Logger::info("PlayTape ReplayController initialized. State=" + std::string(replay_state_to_string(state_)) +
	             ", AutoReplay=" + (is_auto_replay_enabled() ? "ON" : "OFF"));

	// Check if game is already active in foreground upon initialization
	const auto session = GameDiscoveryService::instance().current_session();
	if (session.has_active_game() && session.state == GameSessionState::GameRunningForeground) {
		handle_game_session_changed(session);
	}
	return true;
}

void ReplayController::shutdown()
{
	if (!initialized_.load()) {
		return;
	}

	Logger::info("Shutting down PlayTape ReplayController...");
	initialized_.store(false);

	cancel_scheduled_stop();

	GameDiscoveryService::instance().remove_session_listener(this);

	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		save_requested_.store(false);
		save_op_state_ = ReplaySaveOperationState::Idle;
	}

	{
		std::lock_guard<std::recursive_mutex> lock(listeners_mutex_);
		listeners_.clear();
	}
}

// --- start ---

// The OBS side of a start request; true when the buffer cannot start (the state is then Error).
bool ReplayController::start_blocked_by_obs_locked()
{
	if (test_mode_) {
		return false;
	}
	if (!EncoderManager::instance().hardware_recording_configured()) {
		diagnostics_.last_error = core::core_text("PlayTape.Encoder.HardwareRequired",
			"Nagrywanie wymaga dostępnego enkodera sprzętowego. Sprawdź sterownik karty graficznej.");
		set_state(ReplayState::Error);
		Logger::warning(diagnostics_.last_error);
		return true;
	}
	obs_frontend_ensure_replay_buffer_output();
	obs_output_t *output = obs_frontend_get_replay_buffer_output();
	if (!output) {
		diagnostics_.obs_replay_buffer_configured = false;
		diagnostics_.last_error = "Replay Buffer cannot start: output allocation failed in OBS.";
		set_state(ReplayState::Error);
		Logger::error(diagnostics_.last_error);
		return true;
	}
	obs_output_release(output);
	return false;
}

ReplayController::StartAttempt ReplayController::begin_start(ReplayOwnership initiator)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (is_active_or_starting(state_)) {
		Logger::debug("Start replay ignored: buffer is already active or starting.");
		return StartAttempt::AlreadyActive;
	}
	if (start_blocked_by_obs_locked()) {
		return StartAttempt::Rejected;
	}

	core::DiagnosticsService::instance().info("replay", "start_replay",
		"Initiator=" + std::string(replay_ownership_to_string(initiator)), operation_id("rb_start_"));
	cancel_scheduled_stop();

	const bool manual = initiator != ReplayOwnership::PlayTapeAuto;
	pending_playtape_start_.store(true);
	pending_playtape_manual_start_.store(manual);
	if (manual) {
		user_interrupted_session_ = false; // a manual start clears the manual override
	}

	set_state(ReplayState::Starting);
	diagnostics_.clear_errors();
	return StartAttempt::Proceed;
}

// Calls an OBS frontend function that may throw across the C boundary; never lets it escape.
ReplayController::ObsCallResult ReplayController::call_obs_guarded(void (*call)(), const char *name)
{
	if (test_mode_) {
		return {};
	}
	try {
		call();
		return {};
	} catch (const std::exception &e) {
		Logger::error(std::string("Exception in ") + name + ": " + e.what());
		return {false, false, e.what()};
	} catch (...) {
		Logger::error(std::string("Unknown native exception in ") + name + ".");
		return {false, true, {}};
	}
}

void ReplayController::enter_error_state()
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		set_state(ReplayState::Error);
	}
	notify_listeners();
}

bool ReplayController::start_replay(ReplayOwnership initiator)
{
	PT_ASSERT_MAIN_THREAD();
	const StartAttempt attempt = begin_start(initiator);
	if (attempt == StartAttempt::AlreadyActive) {
		return true;
	}
	notify_listeners();
	if (attempt == StartAttempt::Rejected) {
		return false;
	}

	Logger::info("Invoking obs_frontend_replay_buffer_start() [Initiator: " +
		     std::string(replay_ownership_to_string(initiator)) + "]...");
	if (!call_obs_guarded(obs_frontend_replay_buffer_start, "obs_frontend_replay_buffer_start").ok) {
		enter_error_state();
		return false;
	}
	return true;
}

// --- stop ---

ReplayController::StopAttempt ReplayController::begin_stop(bool user_forced)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (state_ == ReplayState::Saving) {
		Logger::info("Save is in progress. Queueing deferred stop command until save completes.");
		deferred_stop_queued_ = true;
		deferred_stop_user_forced_ = user_forced;
		return StopAttempt::Deferred;
	}
	if (is_stopped_like(state_)) {
		return StopAttempt::NothingToStop;
	}
	// Critical ownership check
	if (ownership_ == ReplayOwnership::ExternalOrUser && !user_forced) {
		Logger::info("Preserving active Replay Buffer: buffer was started externally outside PlayTape.");
		return StopAttempt::Refused;
	}
	if (user_forced) {
		user_interrupted_session_ = true;
		Logger::info("User manually requested Replay Buffer stop. Manual override active for current game session.");
	}
	set_state(ReplayState::Stopping);
	return StopAttempt::Proceed;
}

bool ReplayController::stop_replay(bool user_forced)
{
	PT_ASSERT_MAIN_THREAD();
	switch (begin_stop(user_forced)) {
	case StopAttempt::Deferred:
	case StopAttempt::NothingToStop:
		return true;
	case StopAttempt::Refused:
		return false;
	case StopAttempt::Proceed:
		break;
	}
	notify_listeners();

	Logger::info("Invoking obs_frontend_replay_buffer_stop()...");
	if (!call_obs_guarded(obs_frontend_replay_buffer_stop, "obs_frontend_replay_buffer_stop").ok) {
		enter_error_state();
		return false;
	}
	return true;
}

bool ReplayController::restart_with(std::function<void()> apply)
{
	PT_ASSERT_MAIN_THREAD();
	if (!apply) {
		return false;
	}

	bool apply_now = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		switch (admit_restart(state_, ownership_, restart_pending_)) {
		case RestartAdmission::RefusedExternal:
			Logger::warning("ReplayController: refusing to restart a Replay Buffer controlled outside PlayTape.");
			return false;
		case RestartAdmission::AlreadyPending:
			Logger::debug("ReplayController: settings restart already pending.");
			return false;
		case RestartAdmission::StopFirst:
			restart_pending_ = true;
			restart_apply_ = std::move(apply);
			restart_ownership_ = ownership_;
			break;
		case RestartAdmission::ApplyNow:
			apply_now = true;
			break;
		}
	}

	if (apply_now) { // nothing is running: apply at once
		apply();
		if (!test_mode_) {
			reset_video_and_outputs();
		}
		return true;
	}

	Logger::info("ReplayController: restarting Replay Buffer to apply recording settings...");
	return stop_replay(false);
}

// Canonical thread-safe, non-crashing save entry point
void ReplayController::mark_moment()
{
	const int64_t now = wall_clock_ms();
	const int64_t keep_ms = (static_cast<int64_t>(Config::instance().data().replay_buffer_seconds) + 30) * 1000;
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	bookmarks_.prune(now, keep_ms);
	bookmarks_.add(now);
	Logger::info("UX-13: moment marked (" + std::to_string(bookmarks_.size()) + " in the buffer window).");
}

std::vector<double> ReplayController::mark_ages_seconds() const
{
	const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
				    std::chrono::system_clock::now().time_since_epoch())
				    .count();
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return bookmarks_.ages_seconds(now);
}

double ReplayController::mark_seconds_before_end_of_last_save(double duration_sec) const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	const int64_t end = last_save_request_ms_.load();
	return end > 0 ? bookmarks_.seconds_before_end(end, duration_sec) : -1.0;
}

// --- save ---

// Decides whether a save may start and, when it may, records the request (under the mutex).
ReplayController::SaveAdmission ReplayController::admit_save_request(const std::string &trigger,
								      const std::string &op_id)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);

	// 1. Debounce protection against rapid double-clicks
	if (is_save_debounced(save_op_state_, save_requested_.load())) {
		Logger::warning("Save already requested or in progress; duplicate save request debounced.");
		return SaveAdmission::Debounced;
	}

	// 2. The Replay Buffer must be running
	if (!buffer_allows_save(test_mode_ || obs_frontend_replay_buffer_active(), state_)) {
		diagnostics_.last_error = core::core_text("PlayTape.Replay.ErrBufferInactive", "Nie można zapisać powtórki: Replay Buffer nie jest aktywny. Uruchom Replay Buffer, aby zapisywać klipy.");
		save_op_state_ = ReplaySaveOperationState::Failed;
		Logger::warning(diagnostics_.last_error);
		core::DiagnosticsService::instance().warning("replay", "save_rejected", diagnostics_.last_error, op_id);
		return SaveAdmission::Rejected;
	}

	// 3. Enough free disk space to avoid full-disk write corruption
	if (disk_too_low(free_recordings_disk_gb())) {
		diagnostics_.last_error = core::core_text("PlayTape.Replay.ErrLowDisk", "Zbyt mało miejsca na dysku (< 250 MB). Zwolnij miejsce, aby zapisać powtórkę.");
		save_op_state_ = ReplaySaveOperationState::Failed;
		Logger::error(diagnostics_.last_error);
		core::DiagnosticsService::instance().warning("replay", "save_rejected_low_disk", diagnostics_.last_error, op_id);
		return SaveAdmission::Rejected;
	}

	// 4. Accepted: SaveRequested / Saving
	last_save_request_ms_.store(wall_clock_ms());
	save_requested_.store(true);
	save_op_state_ = ReplaySaveOperationState::SaveRequested;
	++save_generation_;
	set_state(ReplayState::Saving);
	Logger::info("Requesting Replay Buffer save (trigger: " + trigger + ")...");
	return SaveAdmission::Accepted;
}

// The OBS save call, outside the mutex; a failure leaves the Saving state and tells the user.
bool ReplayController::invoke_obs_save()
{
	const ObsCallResult result = call_obs_guarded(obs_frontend_replay_buffer_save, "obs_frontend_replay_buffer_save");
	if (result.ok) {
		return true;
	}
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		save_requested_.store(false);
		save_op_state_ = ReplaySaveOperationState::Failed;
		diagnostics_.last_error = result.unknown
			? core::core_text("PlayTape.Replay.ErrUnknown", "Nieznany błąd podczas wywołania zapisu powtórki.")
			: result.error;
		set_state(ReplayState::Error);
	}
	notify_listeners();
	report_save_error();
	return false;
}

// Watchdog: recover if OBS never confirms the save (main thread timer, no sleeping thread).
void ReplayController::schedule_save_watchdog()
{
	if (test_mode_) {
		return;
	}
	const uint64_t generation = save_generation();
	QMetaObject::invokeMethod(
		qApp,
		[generation]() {
			QTimer::singleShot(kSaveTimeoutMs, qApp, [generation]() {
				ReplayController::instance().on_save_timeout(generation);
			});
		},
		Qt::QueuedConnection);
}

bool ReplayController::RequestSaveReplay(const std::string &trigger)
{
	const std::string op_id = operation_id("rb_save_");
	core::DiagnosticsService::instance().info("replay", "request_save_replay", "Trigger=" + trigger, op_id);

	const SaveAdmission admission = admit_save_request(trigger, op_id);
	if (admission == SaveAdmission::Debounced) {
		return false;
	}
	notify_listeners();
	if (admission == SaveAdmission::Rejected) {
		report_save_error();
		return false;
	}

	// OBS is called outside the critical section.
	if (!invoke_obs_save()) {
		return false;
	}
	schedule_save_watchdog();
	return true;
}

void ReplayController::report_save_error()
{
	std::string err;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		err = diagnostics_.last_error;
	}
	core::post_to_main([err]() { core::NotificationManager::instance().notify_replay_error(err); });
}

void ReplayController::toggle_auto_replay()
{
	set_auto_replay_enabled(!is_auto_replay_enabled());
}

void ReplayController::set_auto_replay_enabled(bool enabled)
{
	Config::instance().data().auto_replay_buffer = enabled;
	Config::instance().save();

	bool is_active = false;
	if (!test_mode_) {
		is_active = obs_frontend_replay_buffer_active();
	}

	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		if (!is_active) {
			set_state(enabled ? ReplayState::Idle : ReplayState::Disabled);
		}
	}

	Logger::info("Auto Replay automation set to: " + std::string(enabled ? "ENABLED" : "DISABLED"));
	notify_listeners();

	// If enabled and game is currently in foreground, start buffer!
	if (enabled) {
		auto session = GameDiscoveryService::instance().current_session();
		if (session.state == GameSessionState::GameRunningForeground) {
			start_replay(ReplayOwnership::PlayTapeAuto);
		}
	}
}

bool ReplayController::is_auto_replay_enabled() const
{
	return Config::instance().data().auto_replay_buffer;
}

ReplayState ReplayController::state() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && obs_initialized() && buffer_vanished(state_, obs_frontend_replay_buffer_active())) {
		return resting_state(is_auto_replay_enabled());
	}
	return state_;
}

ReplaySaveOperationState ReplayController::save_operation_state() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return save_op_state_;
}

ReplayOwnership ReplayController::ownership() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return ownership_;
}

ReplayDiagnostics ReplayController::diagnostics() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return diagnostics_;
}

SavedClipInfo ReplayController::last_saved_clip() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return last_saved_clip_;
}

void ReplayController::add_state_listener(void *subscriber, ReplayStateCallback callback)
{
	std::lock_guard<std::recursive_mutex> lock(listeners_mutex_);
	listeners_[subscriber] = std::move(callback);
}

void ReplayController::remove_state_listener(void *subscriber)
{
	std::lock_guard<std::recursive_mutex> lock(listeners_mutex_);
	listeners_.erase(subscriber);
}

void ReplayController::notify_listeners()
{
	ReplayState current;
	ReplayOwnership owner;
	ReplayDiagnostics diag;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		current = state_;
		owner = ownership_;
		diag = diagnostics_;
	}

	std::unordered_map<void *, ReplayStateCallback> callbacks;
	{
		std::lock_guard<std::recursive_mutex> lock(listeners_mutex_);
		callbacks = listeners_;
	}

	for (const auto &[key, cb] : callbacks) {
		if (cb) {
			try {
				cb(current, owner, diag);
			} catch (const std::exception &e) {
				Logger::error(std::string("Exception in ReplayController state listener: ") + e.what());
			} catch (...) {
				Logger::error("Unknown exception in ReplayController state listener.");
			}
		}
	}
}

void ReplayController::set_state(ReplayState new_state)
{
	state_ = new_state;
}

} // namespace playtape
