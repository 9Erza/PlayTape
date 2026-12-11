#include "capture_state_manager.hpp"
#include "capture_scene_utils.hpp"
#include "core_text.hpp"
#include "game_profile_manager.hpp"
#include "game_discovery_service.hpp"
#include "replay_controller.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "notification_manager.hpp"
#include "main_thread.hpp"

#include "playtape/logic/capture_tick.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <obs.h>
#include <util/platform.h>

#include <QCoreApplication>
#include <QTimer>

#include <chrono>
#include <utility>
#include <vector>

namespace playtape::core {

namespace {

int64_t current_epoch_seconds()
{
	return std::chrono::duration_cast<std::chrono::seconds>(
		std::chrono::system_clock::now().time_since_epoch()).count();
}

int64_t steady_now_ms()
{
	return std::chrono::duration_cast<std::chrono::milliseconds>(
		       std::chrono::steady_clock::now().time_since_epoch())
		.count();
}

bool is_counter_strike(const GameIdentity &identity)
{
	return identity.exe_name == "cs2.exe" || identity.extra_id == "730";
}

std::string game_label(const GameIdentity &identity)
{
	return identity.game_name.empty() ? identity.exe_name : identity.game_name;
}

std::string frameless_message(logic::FramelessAction action)
{
	switch (action) {
	case logic::FramelessAction::CounterStrikeHint:
		return core_text("PlayTape.Capture.Cs2NoFrames", "Counter-Strike 2: jeśli Game Capture nie przesyła klatek (tryb zaufany VAC), przełącz na Window Capture (WGC).");
	case logic::FramelessAction::AntiCheatHint:
		return core_text("PlayTape.Capture.NoFramesAntiCheat", "Brak klatek wideo z gry (blokada antycheat lub tryb pełnoekranowy). Wypróbuj Window Capture.");
	default:
		return core_text("PlayTape.Capture.NoFramesMinimized", "Brak klatek wideo z gry. Upewnij się, że okno gry nie jest zminimalizowane.");
	}
}

std::string connecting_message()
{
	return core_text("PlayTape.Capture.Connecting", "Nawiązywanie połączenia z grą...");
}

// Priority: game profile length > global setting. Deferred by the controller while the replay
// buffer is active.
void activate_game_profile(const GameProfile &profile)
{
	Logger::info("Auto-switching to game profile: '" + profile.profile_id + "' (" + profile.game_name + ")");
	GameProfileManager::instance().apply_profile(profile.profile_id);
	if (profile.replay_seconds > 0 && profile.replay_seconds != Config::instance().data().replay_buffer_seconds) {
		ReplayController::instance().apply_buffer_length(profile.replay_seconds);
	}
}

// The profile that should run for a detected game: a pinned profile wins over auto-switching.
GameProfile resolve_session_profile(const GameIdentity &identity)
{
	auto &profiles = GameProfileManager::instance();
	GameProfile profile = profiles.get_or_create_profile_for_game(identity);
	const std::string active_id = profiles.active_profile_id();
	if (active_id == profile.profile_id) {
		return profile;
	}
	if (profiles.is_profile_pinned(active_id)) {
		Logger::info("Active profile '" + active_id + "' is pinned. Retaining pinned profile instead of auto-switching to '" + profile.game_name + "'.");
		const auto pinned = profiles.find_profile(active_id);
		return pinned ? *pinned : profile;
	}
	activate_game_profile(profile);
	return profile;
}

} // namespace


CaptureStateManager &CaptureStateManager::instance()
{
	static CaptureStateManager s_instance;
	return s_instance;
}

// C-04: hook capture source signals. They may arrive from the capture thread, so the
// state machine is always ticked on the Qt main thread.
void CaptureStateManager::on_capture_source_hooked(void *data, calldata_t *)
{
	auto *mgr = static_cast<CaptureStateManager *>(data);
	if (!mgr) {
		return;
	}
	core::post_to_main([mgr]() { mgr->handle_capture_source_signal(true); });
}

void CaptureStateManager::on_capture_source_unhooked(void *data, calldata_t *)
{
	auto *mgr = static_cast<CaptureStateManager *>(data);
	if (!mgr) {
		return;
	}
	core::post_to_main([mgr]() { mgr->handle_capture_source_signal(false); });
}

void CaptureStateManager::handle_capture_source_signal(bool hooked)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		status_.is_hooked = hooked;
		last_was_hooked_ = false;
		if (!hooked) {
			no_frames_since_ms_ = 0;
		}
	}
	Logger::debug(std::string("CaptureStateManager: OBS capture signal '") +
		      (hooked ? "hooked" : "unhooked") + "'.");
	tick();
}

void CaptureStateManager::watch_capture_source(obs_source_t *source)
{
	if (source == watched_source_) {
		return;
	}
	unwatch_capture_source();
	if (!source) {
		return;
	}

	watched_source_ = obs_source_get_ref(source);
	if (!watched_source_) {
		return;
	}

	if (signal_handler_t *sh = obs_source_get_signal_handler(source)) {
		signal_handler_connect(sh, "hooked", on_capture_source_hooked, this);
		signal_handler_connect(sh, "unhooked", on_capture_source_unhooked, this);
	}
}

void CaptureStateManager::unwatch_capture_source()
{
	if (!watched_source_) {
		return;
	}
	if (signal_handler_t *sh = obs_source_get_signal_handler(watched_source_)) {
		signal_handler_disconnect(sh, "hooked", on_capture_source_hooked, this);
		signal_handler_disconnect(sh, "unhooked", on_capture_source_unhooked, this);
	}
	obs_source_release(watched_source_);
	watched_source_ = nullptr;
}

void CaptureStateManager::start_frame_timer()
{
	if (!qApp) {
		return;
	}
	if (!frame_timer_) {
		frame_timer_ = new QTimer(qApp);
		frame_timer_->setInterval(1000);
		frame_timer_->setTimerType(Qt::CoarseTimer);
		QObject::connect(frame_timer_, &QTimer::timeout, qApp, [this]() { tick(); });
	}
	if (!frame_timer_->isActive()) {
		frame_timer_->start();
	}
}

void CaptureStateManager::stop_frame_timer()
{
	if (frame_timer_ && frame_timer_->isActive()) {
		frame_timer_->stop();
	}
}

bool CaptureStateManager::initialize()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (initialized_) {
		return true;
	}

	Logger::info("Initializing CaptureStateManager...");
	initialized_ = true;

	status_.state = CaptureState::NotDetected;
	status_.method = CaptureMethod::GameCapture;
	status_.aspect_mode = AspectRatioMode::Fit;
	status_.diagnostic_message = core_text("PlayTape.Capture.WaitingForGame", "Oczekiwanie na uruchomienie gry");
	status_.last_status_change_epoch = current_epoch_seconds();

	return true;
}

void CaptureStateManager::shutdown()
{
	stop_frame_timer();
	unwatch_capture_source();
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		if (!initialized_) {
			return;
		}
		initialized_ = false;
	}
	{
		std::lock_guard<std::mutex> lk(listeners_mutex_);
		listeners_.clear();
	}
	Logger::info("CaptureStateManager shut down.");
}

CaptureStatus CaptureStateManager::status() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return status_;
}

CaptureState CaptureStateManager::state() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return status_.state;
}

CaptureMethod CaptureStateManager::active_method() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return status_.method;
}

bool CaptureStateManager::should_fallback_to_window_capture(CaptureMethod method, bool manual_override,
							     int64_t no_frames_ms,
							     ReplaySaveOperationState save_state)
{
	if (method != CaptureMethod::GameCapture || manual_override) {
		return false;
	}
	if (save_state == ReplaySaveOperationState::Saving || save_state == ReplaySaveOperationState::SaveRequested) {
		return false;
	}
	return no_frames_ms >= kFallbackNoFramesMs;
}

void CaptureStateManager::apply_automatic_fallback()
{
	std::string profile_id;
	std::string game_title;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		Logger::info("CaptureStateManager: Game Capture produced no frames for " +
			     std::to_string(kFallbackNoFramesMs / 1000) +
			     "s. Auto-switching to Window Capture (WGC) fallback.");
		status_.method = CaptureMethod::WindowCapture;
		status_.retry_count = 0;
		no_frames_since_ms_ = 0;
		current_profile_.capture_method = CaptureMethod::WindowCapture;
		current_profile_.active_capture_method = CaptureMethod::WindowCapture;
		profile_id = current_profile_.profile_id;
		game_title = current_profile_.game_name.empty() ? current_identity_.exe_name : current_profile_.game_name;
	}

	// Persist so the next session starts with WGC; not a manual override.
	if (!profile_id.empty()) {
		GameProfileManager::instance().update_active_capture_method(profile_id, CaptureMethod::WindowCapture);
	}
	if (!test_mode_ && current_session_state_ == GameSessionState::GameRunningForeground) {
		sync_scene_source(true);
	}
	NotificationManager::instance().notify_capture_fallback(game_title);
}

void CaptureStateManager::set_preferred_method(CaptureMethod method)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		status_.method = method;
		status_.retry_count = 0;
		current_profile_.capture_method = method;
		current_profile_.active_capture_method = method;
		current_profile_.manual_override = true;
	}
	if (!current_profile_.profile_id.empty()) {
		GameProfileManager::instance().update_capture_method(current_profile_.profile_id, method);
	}
	if (current_session_state_ == GameSessionState::GameRunningForeground) {
		sync_scene_source(true);
	}
	tick();
}

void CaptureStateManager::handle_profile_changed(const GameProfile &profile)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	current_profile_ = profile;
	status_.method = profile.capture_method;
	status_.aspect_mode = profile.aspect_ratio_mode;
	status_.scene_name = profile.scene_name;
}

// Moves to `state` and tells the listeners (outside the lock).
void CaptureStateManager::transition_to(CaptureState state, const std::string &diag)
{
	CaptureStatus notify_status;
	bool should_notify = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		should_notify = update_state_internal(state, diag, notify_status);
	}
	if (should_notify) {
		notify_listeners(notify_status);
	}
}

void CaptureStateManager::on_game_foreground(const GameSessionInfo &session)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		current_identity_ = session.identity;
	}
	const GameProfile profile = resolve_session_profile(session.identity);
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		current_profile_ = profile;
		status_.method = profile.capture_method;
		status_.aspect_mode = profile.aspect_ratio_mode;
		status_.scene_name = profile.scene_name;
		status_.retry_count = 0;
	}
	transition_to(CaptureState::Preparing, connecting_message());

	sync_scene_source(false);
	// C-04: frame-size polling only while the game is in front.
	if (!test_mode_) {
		start_frame_timer();
	}
	tick();
}

void CaptureStateManager::on_game_background()
{
	stop_frame_timer();
	transition_to(CaptureState::TemporarilyUnavailable, core_text("PlayTape.Capture.Background", "Gra w tle (Alt+Tab)"));
}

void CaptureStateManager::reset_capture_tracking_locked()
{
	status_.width = 0;
	status_.height = 0;
	status_.is_hooked = false;
	status_.retry_count = 0;
	last_was_hooked_ = false;
	last_scaled_w_ = 0;
	last_scaled_h_ = 0;
}

void CaptureStateManager::on_game_stopped()
{
	stop_frame_timer();
	unwatch_capture_source();
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		reset_capture_tracking_locked();
	}
	transition_to(CaptureState::Stopped, core_text("PlayTape.Capture.GameClosed", "Gra została zamknięta"));
}

void CaptureStateManager::handle_game_session_changed(const GameSessionInfo &session)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		current_session_state_ = session.state;
	}
	switch (session.state) {
	case GameSessionState::GameRunningForeground:
		on_game_foreground(session);
		break;
	case GameSessionState::GameRunningBackground:
		on_game_background();
		break;
	case GameSessionState::GameExited:
	case GameSessionState::NotRunning:
		on_game_stopped();
		break;
	default:
		break; // Candidate / DetectionUnavailable: nothing to do for the capture
	}
}

// Frames arrive: record the size and keep the source fitted to the canvas.
bool CaptureStateManager::record_frames_locked(const SourceFrame &frame, CaptureStatus &out_status)
{
	no_frames_since_ms_ = 0;
	status_.width = frame.width;
	status_.height = frame.height;
	status_.retry_count = 0;
	status_.is_hooked = true;
	status_.has_active_frames = true;
	status_.last_frame_ts = static_cast<uint64_t>(current_epoch_seconds());
	const char *source_name = obs_source_get_name(frame.source);
	status_.source_name = source_name ? source_name : "";
	auto_fit_locked(frame);

	const std::string method = status_.method == CaptureMethod::WindowCapture ? "WGC" : "Hook";
	return update_state_internal(CaptureState::Capturing,
				     "Przechwytywanie aktywne: " + std::to_string(frame.width) + "x" +
					     std::to_string(frame.height) + " (" + method + ")",
				     out_status);
}

// P0-2 B: fit the source to the OBS canvas on the first hook and whenever the game's size changes.
void CaptureStateManager::auto_fit_locked(const SourceFrame &frame)
{
	logic::AutoFitInput fit;
	fit.manual_aspect = status_.aspect_mode == AspectRatioMode::Manual;
	fit.auto_fit_enabled = current_profile_.auto_fit_mode;
	fit.was_hooked = last_was_hooked_;
	fit.last_width = last_scaled_w_;
	fit.last_height = last_scaled_h_;
	fit.width = frame.width;
	fit.height = frame.height;
	if (!logic::needs_auto_fit(fit)) {
		return;
	}
	apply_aspect_ratio_transform(frame.item, status_.aspect_mode, frame.width, frame.height);
	last_scaled_w_ = frame.width;
	last_scaled_h_ = frame.height;
	last_was_hooked_ = true;
	Logger::info("CaptureStateManager: Auto-fitted game source (" + std::to_string(frame.width) + "x" +
		     std::to_string(frame.height) + ") with mode: " + aspect_ratio_mode_to_string(status_.aspect_mode));
}

// No frames yet: count the ticks, decide between the grace period, the WGC fallback (C-01) and a hint.
CaptureStateManager::TickOutcome CaptureStateManager::tick_frameless_locked(CaptureStatus &out_status)
{
	status_.retry_count++;
	status_.has_active_frames = false;
	status_.is_hooked = false;
	last_was_hooked_ = false;
	last_scaled_w_ = 0;
	last_scaled_h_ = 0;

	// The tick rate depends on the UI timer, so the fallback is time-based. Allowed while
	// buffering, never during a save.
	const int64_t now_ms = steady_now_ms();
	if (no_frames_since_ms_ == 0) {
		no_frames_since_ms_ = now_ms;
	}
	logic::FramelessInput input;
	input.retry_count = static_cast<int>(status_.retry_count);
	input.game_capture = status_.method == CaptureMethod::GameCapture;
	input.counter_strike = is_counter_strike(current_identity_);
	input.fallback_due = should_fallback_to_window_capture(status_.method, current_profile_.manual_override,
							       now_ms - no_frames_since_ms_,
							       ReplayController::instance().save_operation_state());
	const logic::FramelessAction action = logic::decide_frameless_action(input);
	switch (action) {
	case logic::FramelessAction::FallbackToWindowCapture:
		return {false, true};
	case logic::FramelessAction::Connecting:
		return {update_state_internal(CaptureState::Preparing, connecting_message(), out_status), false};
	default:
		return {update_state_internal(CaptureState::CaptureFailed, frameless_message(action), out_status), false};
	}
}

CaptureStateManager::TickOutcome CaptureStateManager::tick_with_item_locked(obs_sceneitem_t *item,
									    CaptureStatus &out_status)
{
	obs_source_t *source = obs_sceneitem_get_source(item);
	watch_capture_source(source);
	const SourceFrame frame{item, source, obs_source_get_width(source), obs_source_get_height(source)};
	if (frame.width > 0 && frame.height > 0) {
		return {record_frames_locked(frame, out_status), false};
	}
	return tick_frameless_locked(out_status);
}

CaptureStateManager::TickOutcome CaptureStateManager::tick_foreground_locked(CaptureStatus &out_status)
{
	if (!obs_initialized()) {
		return {};
	}
	ProfileScene scene(current_profile_.scene_name, true);
	if (!scene.get()) {
		return {};
	}
	obs_sceneitem_t *item = find_managed_capture_item(scene.get());
	if (!item) {
		const std::string msg = core_text("PlayTape.Capture.PreparingSource", "Przygotowywanie źródła przechwytywania...");
		return {update_state_internal(CaptureState::Preparing, msg, out_status), false};
	}
	return tick_with_item_locked(item, out_status);
}

CaptureStateManager::TickOutcome CaptureStateManager::evaluate_tick_locked(CaptureStatus &out_status)
{
	if (current_session_state_ != GameSessionState::GameRunningForeground) {
		no_frames_since_ms_ = 0; // only count frameless time while the game is in front
	}
	switch (current_session_state_) {
	case GameSessionState::NotRunning:
	case GameSessionState::GameExited:
		return {update_state_internal(CaptureState::NotDetected, core_text("PlayTape.Capture.WaitingForGame", "Oczekiwanie na uruchomienie gry"), out_status), false};
	case GameSessionState::GameRunningBackground:
		return {update_state_internal(CaptureState::TemporarilyUnavailable, core_text("PlayTape.Capture.Background", "Gra w tle (Alt+Tab)"), out_status), false};
	default:
		return tick_foreground_locked(out_status);
	}
}

void CaptureStateManager::tick()
{
	if (test_mode_) {
		return;
	}
	CaptureStatus notify_status;
	TickOutcome outcome;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		outcome = evaluate_tick_locked(notify_status);
	}
	if (outcome.fallback) {
		apply_automatic_fallback();
		return;
	}
	if (outcome.notify) {
		notify_listeners(notify_status);
	}
}

void CaptureStateManager::inject_state(CaptureState state, uint32_t width, uint32_t height, const std::string &diag)
{
	CaptureStatus notify_status;
	bool should_notify = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		status_.width = width;
		status_.height = height;
		status_.is_hooked = (width > 0 && height > 0);
		should_notify = update_state_internal(state, diag, notify_status);
	}
	if (should_notify) {
		notify_listeners(notify_status);
	}
}

bool CaptureStateManager::status_would_change(CaptureState state, const std::string &diag) const
{
	if (status_.state != state) return true;
	if (diag.empty()) return false;
	return status_.diagnostic_message != diag;
}

// N-02: losing a capture that was working is worth a notification; a game that never hooked
// (or a normal exit) is not. Notices are debounced.
void CaptureStateManager::notify_capture_lost_locked()
{
	const int64_t now = current_epoch_seconds();
	if (!logic::capture_lost_notice_due(now, last_capture_lost_notify_s_)) {
		return;
	}
	last_capture_lost_notify_s_ = now;
	const std::string game = game_label(current_identity_);
	post_to_main([game]() { NotificationManager::instance().notify_capture_lost(game); });
}

void CaptureStateManager::track_capture_session_locked(CaptureState state)
{
	switch (state) {
	case CaptureState::Capturing:
		had_capture_this_session_ = true;
		break;
	case CaptureState::Stopped:
	case CaptureState::NotDetected:
		had_capture_this_session_ = false;
		break;
	case CaptureState::CaptureFailed:
		if (had_capture_this_session_ && status_.state != CaptureState::CaptureFailed) {
			notify_capture_lost_locked();
		}
		break;
	default:
		break;
	}
}

bool CaptureStateManager::update_state_internal(CaptureState state, const std::string &diag, CaptureStatus &out_status)
{
	track_capture_session_locked(state);
	if (!status_would_change(state, diag)) {
		return false;
	}
	status_.state = state;
	if (!diag.empty()) {
		status_.diagnostic_message = diag;
	}
	status_.last_status_change_epoch = current_epoch_seconds();
	out_status = status_;
	return true;
}


void CaptureStateManager::add_status_listener(void *subscriber, CaptureStateCallback cb)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	listeners_[subscriber] = std::move(cb);
}

void CaptureStateManager::remove_status_listener(void *subscriber)
{
	std::lock_guard<std::mutex> lock(listeners_mutex_);
	listeners_.erase(subscriber);
}

void CaptureStateManager::notify_listeners(const CaptureStatus &status)
{
	std::unordered_map<void *, CaptureStateCallback> cbs;
	{
		std::lock_guard<std::mutex> lock(listeners_mutex_);
		cbs = listeners_;
	}
	for (const auto &[key, cb] : cbs) {
		if (cb) {
			try {
				cb(status);
			} catch (const std::exception &e) {
				Logger::error(std::string("Exception in CaptureStateManager listener: ") + e.what());
			} catch (...) {
				Logger::error("Unknown exception in CaptureStateManager listener.");
			}
		}
	}
}

} // namespace playtape::core
