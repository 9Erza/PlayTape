#include "replay_controller.hpp"
#include "core_text.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "encoder_manager.hpp"
#include "game_discovery_service.hpp"
#include "diagnostics_service.hpp"
#include "recording_diagnostics.hpp"
#include "recording_profile.hpp"
#include "obs_profile_migration.hpp"
#include "main_thread.hpp"
#include "notification_manager.hpp"
#include "path_utils.hpp"
#include "frontend/obs_frontend_gateway.hpp"

#include <QCoreApplication>
#include <QMetaObject>
#include <QTimer>
#include <QWidget>

#include <util/bmem.h>
#include <util/config-file.h>
#include <util/platform.h>
#include <algorithm>
#include <filesystem>
#include <chrono>
#include <iostream>

namespace fs = std::filesystem;

namespace playtape {

namespace {

// Helper: check scene item callback for capture sources
struct SceneInspectContext {
	CaptureSourceStatus status = CaptureSourceStatus::Missing;
	bool has_visible_sources = false;
};

// R-06: ResetVideo recreates the video thread with the new resolution/FPS. It must only
// run when no output is active; ResetOutputs is safe after the replay buffer stopped.
void reset_video_and_outputs_from_controller()
{
	if (!obs_initialized()) {
		return;
	}
	QWidget *main_window = static_cast<QWidget *>(obs_frontend_get_main_window());
	if (!main_window) {
		return;
	}
	const bool outputs_active = obs_frontend_streaming_active() || obs_frontend_recording_active();
	if (!outputs_active) {
		QMetaObject::invokeMethod(main_window, "ResetVideo");
	} else {
		Logger::warning("ReplayController: recording/streaming active, skipping ResetVideo after settings change.");
	}
	QMetaObject::invokeMethod(main_window, "ResetOutputs");
}

bool inspect_scene_item_cb(obs_scene_t *, obs_sceneitem_t *item, void *param)
{
	auto *ctx = static_cast<SceneInspectContext *>(param);
	if (!item) {
		return true;
	}

	if (!obs_sceneitem_visible(item)) {
		return true; // Item is hidden, keep searching
	}

	obs_source_t *source = obs_sceneitem_get_source(item);
	if (!source) {
		return true;
	}

	ctx->has_visible_sources = true;
	const char *id = obs_source_get_id(source);
	if (!id) {
		return true;
	}

	std::string source_id(id);
	if (source_id == "game_capture") {
		ctx->status = CaptureSourceStatus::ReadyGameCapture;
		return false; // Found best match, stop enumeration
	}
	if (source_id == "window_capture") {
		if (ctx->status != CaptureSourceStatus::ReadyGameCapture) {
			ctx->status = CaptureSourceStatus::ReadyWindowCapture;
		}
	} else if (source_id == "monitor_capture") {
		if (ctx->status == CaptureSourceStatus::Missing || ctx->status == CaptureSourceStatus::ReadySynthetic) {
			ctx->status = CaptureSourceStatus::ReadyDisplayCapture;
		}
	} else if (source_id == "color_source" || source_id == "image_source") {
		if (ctx->status == CaptureSourceStatus::Missing) {
			ctx->status = CaptureSourceStatus::ReadySynthetic;
		}
	}

	return true;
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

void ReplayController::refresh_obs_configuration()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	diagnostics_.clear_errors();

	if (test_mode_) {
		diagnostics_.obs_replay_buffer_configured = true;
		diagnostics_.obs_configured_duration_sec = Config::instance().data().replay_buffer_seconds;
		check_current_scene_capture_source();
		return;
	}

	// R-05: normalize pre-PlayTape OBS profile values once; afterwards they are user settings.
	if (!Config::instance().data().migrated_obs_defaults_v1) {
		if (config_t *cfg = obs_frontend_get_profile_config()) {
			if (core::migrate_obs_profile_defaults_v1(cfg)) {
				config_save_safe(cfg, "tmp", nullptr);
				Logger::info("ReplayController: migrated OBS profile defaults (v1).");
			}
			Config::instance().data().migrated_obs_defaults_v1 = true;
			Config::instance().save();
		}
	}

	obs_frontend_ensure_replay_buffer_output();
	obs_output_t *output = obs_frontend_get_replay_buffer_output();
	if (output) {
		diagnostics_.obs_replay_buffer_configured = true;
		obs_data_t *settings = obs_output_get_settings(output);
		if (settings) {
			diagnostics_.obs_configured_duration_sec = static_cast<uint32_t>(obs_data_get_int(settings, "max_time_sec"));
			obs_data_release(settings);
		}
		obs_output_release(output);
	} else {
		diagnostics_.obs_replay_buffer_configured = false;
		diagnostics_.obs_configured_duration_sec = 0;
	}

	check_current_scene_capture_source();
}

CaptureSourceStatus ReplayController::check_current_scene_capture_source()
{
	if (test_mode_) {
		diagnostics_.capture_status = CaptureSourceStatus::ReadyGameCapture;
		return CaptureSourceStatus::ReadyGameCapture;
	}

	obs_source_t *scene_source = obs_frontend_get_current_scene();
	if (!scene_source) {
		diagnostics_.capture_status = CaptureSourceStatus::NoScene;
		return CaptureSourceStatus::NoScene;
	}

	obs_scene_t *scene = obs_scene_from_source(scene_source);
	SceneInspectContext ctx;

	if (scene) {
		obs_scene_enum_items(scene, inspect_scene_item_cb, &ctx);
	}
	obs_source_release(scene_source);

	diagnostics_.capture_status = ctx.status;
	return ctx.status;
}

bool ReplayController::start_replay(ReplayOwnership initiator)
{
	PT_ASSERT_MAIN_THREAD();
	bool should_start_obs = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);

		if (state_ == ReplayState::Buffering || state_ == ReplayState::Starting || state_ == ReplayState::ExternallyControlled) {
			Logger::debug("Start replay ignored: buffer is already active or starting.");
			return true;
		}

		// Verify OBS Replay Buffer is configured and ensure output exists
		if (!test_mode_) {
			if (!EncoderManager::instance().hardware_recording_configured()) {
				diagnostics_.last_error = core::core_text("PlayTape.Encoder.HardwareRequired",
					"Nagrywanie wymaga dostępnego enkodera sprzętowego. Sprawdź sterownik karty graficznej.");
				set_state(ReplayState::Error);
				Logger::warning(diagnostics_.last_error);
				goto output_fail;
			}
			obs_frontend_ensure_replay_buffer_output();
			obs_output_t *output = obs_frontend_get_replay_buffer_output();
			if (!output) {
				diagnostics_.obs_replay_buffer_configured = false;
				diagnostics_.last_error = "Replay Buffer cannot start: output allocation failed in OBS.";
				set_state(ReplayState::Error);
				Logger::error(diagnostics_.last_error);
				should_start_obs = false;
				goto output_fail;
			}
			obs_output_release(output);
		}

		std::string op_id = "rb_start_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count());
		core::DiagnosticsService::instance().info("replay", "start_replay",
			"Initiator=" + std::string(replay_ownership_to_string(initiator)), op_id);

		cancel_scheduled_stop();

		if (initiator == ReplayOwnership::PlayTapeAuto) {
			pending_playtape_start_.store(true);
			pending_playtape_manual_start_.store(false);
		} else {
			pending_playtape_start_.store(true);
			pending_playtape_manual_start_.store(true);
			user_interrupted_session_ = false; // Manual start clears manual override
		}

		set_state(ReplayState::Starting);
		diagnostics_.clear_errors();
		should_start_obs = true;
	}

	notify_listeners();

	if (!should_start_obs) {
		return false;
	}

	Logger::info("Invoking obs_frontend_replay_buffer_start() [Initiator: " +
	             std::string(replay_ownership_to_string(initiator)) + "]...");
	if (!test_mode_) {
		try {
			obs_frontend_replay_buffer_start();
		} catch (const std::exception &e) {
			Logger::error(std::string("Exception in obs_frontend_replay_buffer_start: ") + e.what());
			{
				std::lock_guard<std::recursive_mutex> lock(mutex_);
				set_state(ReplayState::Error);
			}
			notify_listeners();
			return false;
		} catch (...) {
			Logger::error("Unknown native exception in obs_frontend_replay_buffer_start.");
			{
				std::lock_guard<std::recursive_mutex> lock(mutex_);
				set_state(ReplayState::Error);
			}
			notify_listeners();
			return false;
		}
	}
	return true;

output_fail:
	notify_listeners();
	return false;
}

bool ReplayController::stop_replay(bool user_forced)
{
	PT_ASSERT_MAIN_THREAD();
	bool should_stop = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);

		if (state_ == ReplayState::Saving) {
			Logger::info("Save is in progress. Queueing deferred stop command until save completes.");
			deferred_stop_queued_ = true;
			deferred_stop_user_forced_ = user_forced;
			return true;
		}

		if (state_ == ReplayState::Idle || state_ == ReplayState::Disabled || state_ == ReplayState::Stopping) {
			return true;
		}

		// Critical Ownership check
		if (ownership_ == ReplayOwnership::ExternalOrUser && !user_forced) {
			Logger::info("Preserving active Replay Buffer: buffer was started externally outside PlayTape.");
			return false;
		}

		if (user_forced) {
			user_interrupted_session_ = true;
			Logger::info("User manually requested Replay Buffer stop. Manual override active for current game session.");
		}

		set_state(ReplayState::Stopping);
		should_stop = true;
	}

	notify_listeners();

	Logger::info("Invoking obs_frontend_replay_buffer_stop()...");
	if (!test_mode_) {
		try {
			obs_frontend_replay_buffer_stop();
		} catch (const std::exception &e) {
			Logger::error(std::string("Exception in obs_frontend_replay_buffer_stop: ") + e.what());
			{
				std::lock_guard<std::recursive_mutex> lock(mutex_);
				set_state(ReplayState::Error);
			}
			notify_listeners();
			return false;
		} catch (...) {
			Logger::error("Unknown native exception in obs_frontend_replay_buffer_stop.");
			{
				std::lock_guard<std::recursive_mutex> lock(mutex_);
				set_state(ReplayState::Error);
			}
			notify_listeners();
			return false;
		}
	}
	return true;
}

bool ReplayController::restart_with(std::function<void()> apply)
{
	PT_ASSERT_MAIN_THREAD();
	if (!apply) {
		return false;
	}

	bool apply_immediately = false;
	bool stop_now = false;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);

		if (state_ == ReplayState::Idle || state_ == ReplayState::Disabled || state_ == ReplayState::Error) {
			apply_immediately = true;
		} else if (ownership_ == ReplayOwnership::ExternalOrUser) {
			Logger::warning("ReplayController: refusing to restart a Replay Buffer controlled outside PlayTape.");
			return false;
		} else if (restart_pending_) {
			Logger::debug("ReplayController: settings restart already pending.");
			return false;
		} else {
			restart_pending_ = true;
			restart_apply_ = std::move(apply);
			restart_ownership_ = ownership_;
			stop_now = true;
		}
	}

	if (apply_immediately) {
		apply();
		if (!test_mode_) {
			reset_video_and_outputs_from_controller();
		}
		return true;
	}

	Logger::info("ReplayController: restarting Replay Buffer to apply recording settings...");
	if (!stop_now) {
		return false;
	}
	return stop_replay(false);
}

// Canonical thread-safe, non-crashing save entry point
void ReplayController::mark_moment()
{
	const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
				    std::chrono::system_clock::now().time_since_epoch())
				    .count();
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

bool ReplayController::RequestSaveReplay(const std::string &trigger)
{
	std::string op_id = "rb_save_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::steady_clock::now().time_since_epoch()).count());
	core::DiagnosticsService::instance().info("replay", "request_save_replay", "Trigger=" + trigger, op_id);

	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);

		// 1. Debounce protection against rapid double-clicks
		if (save_op_state_ == ReplaySaveOperationState::Saving ||
		    save_op_state_ == ReplaySaveOperationState::SaveRequested ||
		    save_requested_.load()) {
			Logger::warning("Save already requested or in progress; duplicate save request debounced.");
			return false;
		}

		// 2. State verification: ensure Replay Buffer is running
		bool is_active = test_mode_ || obs_frontend_replay_buffer_active();
		if (!is_active && state_ != ReplayState::Buffering && state_ != ReplayState::ExternallyControlled) {
			diagnostics_.last_error = core::core_text("PlayTape.Replay.ErrBufferInactive", "Nie można zapisać powtórki: Replay Buffer nie jest aktywny. Uruchom Replay Buffer, aby zapisywać klipy.");
			save_op_state_ = ReplaySaveOperationState::Failed;
			Logger::warning(diagnostics_.last_error);
			core::DiagnosticsService::instance().warning("replay", "save_rejected", diagnostics_.last_error, op_id);
			goto save_fail;
		}

		// 3. Disk space check: ensure disk has enough free space to avoid full-disk write corruption
		{
			std::string rec_path = Config::instance().data().recordings_path;
			if (rec_path.empty()) rec_path = ".";
			double free_gb = core::RecordingDiagnosticsService::get_free_disk_space_gb(rec_path);
			if (free_gb > 0.0 && free_gb < 0.25) { // < 250 MB
				diagnostics_.last_error = core::core_text("PlayTape.Replay.ErrLowDisk", "Zbyt mało miejsca na dysku (< 250 MB). Zwolnij miejsce, aby zapisać powtórkę.");
				save_op_state_ = ReplaySaveOperationState::Failed;
				Logger::error(diagnostics_.last_error);
				core::DiagnosticsService::instance().warning("replay", "save_rejected_low_disk", diagnostics_.last_error, op_id);
				goto save_fail;
			}
		}

		// 4. Update operation state to SaveRequested / Saving
		last_save_request_ms_.store(std::chrono::duration_cast<std::chrono::milliseconds>(
						    std::chrono::system_clock::now().time_since_epoch())
						    .count());
		save_requested_.store(true);
		save_op_state_ = ReplaySaveOperationState::SaveRequested;
		++save_generation_;
		set_state(ReplayState::Saving);

		Logger::info("Requesting Replay Buffer save (trigger: " + trigger + ")...");
	} // mutex_ is safely released before calling external OBS frontend API

	notify_listeners();

	// 5. Safely invoke OBS native replay buffer save outside critical section
	if (!test_mode_) {
		try {
			obs_frontend_replay_buffer_save();
		} catch (const std::exception &e) {
			Logger::error(std::string("Exception in obs_frontend_replay_buffer_save: ") + e.what());
			{
				std::lock_guard<std::recursive_mutex> lock(mutex_);
				save_requested_.store(false);
				save_op_state_ = ReplaySaveOperationState::Failed;
				diagnostics_.last_error = e.what();
				set_state(ReplayState::Error);
			}
			notify_listeners();
			report_save_error();
			return false;
		} catch (...) {
			Logger::error("Unknown native exception in obs_frontend_replay_buffer_save.");
			{
				std::lock_guard<std::recursive_mutex> lock(mutex_);
				save_requested_.store(false);
				save_op_state_ = ReplaySaveOperationState::Failed;
				diagnostics_.last_error = core::core_text("PlayTape.Replay.ErrUnknown", "Nieznany błąd podczas wywołania zapisu powtórki.");
				set_state(ReplayState::Error);
			}
			notify_listeners();
			report_save_error();
			return false;
		}
	}

	// 6. Watchdog: recover if OBS never confirms the save (main thread timer, no sleeping thread)
	if (!test_mode_) {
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
	return true;

save_fail:
	notify_listeners();
	report_save_error();
	return false;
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
	if (!test_mode_ && obs_initialized()) {
		if (!obs_frontend_replay_buffer_active() &&
		    (state_ == ReplayState::Buffering || state_ == ReplayState::ExternallyControlled)) {
			return is_auto_replay_enabled() ? ReplayState::Idle : ReplayState::Disabled;
		}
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

void ReplayController::handle_frontend_event(enum obs_frontend_event event)
{
	bool notify = false;
	bool perform_stop = false;
	bool perform_stop_forced = false;
	bool check_game_session = false;
	bool perform_restart = false;
	bool restart_start_after = false;
	ReplayOwnership restart_owner = ReplayOwnership::None;
	std::function<void()> restart_apply;

	{
		std::unique_lock<std::recursive_mutex> lock(mutex_);

		switch (event) {
		case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTING:
			if (state_ != ReplayState::Starting) {
				set_state(ReplayState::Starting);
				notify = true;
			}
			break;

		case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
			if (pending_playtape_start_.load()) {
				ownership_ = pending_playtape_manual_start_.load()
					? ReplayOwnership::PlayTapeManual
					: ReplayOwnership::PlayTapeAuto;
				pending_playtape_start_.store(false);
				pending_playtape_manual_start_.store(false);
			} else {
				ownership_ = ReplayOwnership::ExternalOrUser;
			}

			set_state(ownership_ == ReplayOwnership::ExternalOrUser
				? ReplayState::ExternallyControlled
				: ReplayState::Buffering);

			diagnostics_.clear_errors();
			Logger::info("OBS event: REPLAY_BUFFER_STARTED. Ownership: " +
			             std::string(replay_ownership_to_string(ownership_)));
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING:
			save_requested_.store(true);
			save_op_state_ = ReplaySaveOperationState::Saving;
			set_state(ReplayState::Saving);
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED: {
			save_requested_.store(false);
			save_op_state_ = ReplaySaveOperationState::Saved;

			if (!test_mode_) {
				char *last_path = obs_frontend_get_last_replay();
				if (last_path && *last_path) {
					last_saved_clip_.path = last_path;
					bfree(last_path);

					try {
						// L-12: the OBS path is UTF-8; fs::path(std::string) would use the ANSI code page.
						const fs::path saved_path = core::to_path(last_saved_clip_.path);
						if (fs::exists(saved_path)) {
							last_saved_clip_.file_size_bytes = fs::file_size(saved_path);
							last_saved_clip_.exists = true;
						}
					} catch (...) {
						last_saved_clip_.exists = false;
					}

					// Format current time
					auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
					char time_buf[64];
					struct tm timeinfo;
#if defined(_WIN32)
					localtime_s(&timeinfo, &now);
#else
					localtime_r(&now, &timeinfo);
#endif
					strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", &timeinfo);
					last_saved_clip_.timestamp_str = time_buf;

					Logger::info("OBS event: REPLAY_BUFFER_SAVED -> " + last_saved_clip_.path +
					             " (" + std::to_string(last_saved_clip_.file_size_bytes) + " bytes)");
				}
			}

			// Leave Saving first: stop_replay() re-queues the stop while state_ is Saving,
			// so a deferred stop would otherwise never run.
			set_state(ownership_ == ReplayOwnership::ExternalOrUser
				? ReplayState::ExternallyControlled
				: ReplayState::Buffering);
			if (deferred_stop_queued_) {
				deferred_stop_queued_ = false;
				perform_stop_forced = deferred_stop_user_forced_;
				perform_stop = true;
				Logger::info("Processing deferred stop command after save completed.");
			}
			notify = true;
			break;
		}

		case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPING:
			set_state(ReplayState::Stopping);
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
			ownership_ = ReplayOwnership::None;
			bookmarks_.clear(); // marks point into the footage that just went away
			pending_playtape_start_.store(false);
			pending_playtape_manual_start_.store(false);
			deferred_stop_queued_ = false;
			save_requested_.store(false);
			save_op_state_ = ReplaySaveOperationState::Idle;

			set_state(is_auto_replay_enabled() ? ReplayState::Idle : ReplayState::Disabled);
			Logger::info("OBS event: REPLAY_BUFFER_STOPPED.");
			if (deferred_buffer_length_ > 0) {
				Logger::info("Applying deferred Replay Buffer duration: " + std::to_string(deferred_buffer_length_) + "s.");
				const uint32_t pending = deferred_buffer_length_;
				deferred_buffer_length_ = 0;
				write_buffer_length_to_obs(pending);
			}
			if (restart_pending_) {
				restart_pending_ = false;
				restart_apply = std::move(restart_apply_);
				restart_apply_ = nullptr;
				restart_owner = restart_ownership_;
				restart_ownership_ = ReplayOwnership::None;
				const bool game_running = last_session_state_ == GameSessionState::GameRunningForeground ||
							  last_session_state_ == GameSessionState::GameRunningBackground;
				restart_start_after = restart_owner == ReplayOwnership::PlayTapeAuto ? game_running
						    : restart_owner == ReplayOwnership::PlayTapeManual;
				perform_restart = true;
				Logger::info("Replay buffer stopped for settings restart; applying settings" +
					     std::string(restart_start_after ? " and restarting the buffer." : " without restarting."));
			}
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_FINISHED_LOADING:
			lock.unlock();
			refresh_obs_configuration();
			lock.lock();
			if (!test_mode_ && obs_frontend_replay_buffer_active()) {
				ownership_ = ReplayOwnership::ExternalOrUser;
				set_state(ReplayState::ExternallyControlled);
			} else if (is_auto_replay_enabled()) {
				check_game_session = true;
			}
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_PROFILE_CHANGED:
			lock.unlock();
			refresh_obs_configuration();
			lock.lock();
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
			lock.unlock();
			check_current_scene_capture_source();
			lock.lock();
			notify = true;
			break;

		case OBS_FRONTEND_EVENT_EXIT:
			cancel_scheduled_stop();
			ownership_ = ReplayOwnership::None;
			restart_pending_ = false;
			restart_apply_ = nullptr;
			restart_ownership_ = ReplayOwnership::None;
			set_state(ReplayState::Disabled);
			break;

		default:
			break;
		}
	}

	if (perform_stop) {
		stop_replay(perform_stop_forced);
	}

	if (perform_restart) {
		if (restart_apply) {
			restart_apply();
		}
		if (!test_mode_) {
			reset_video_and_outputs_from_controller();
		}
		if (restart_start_after) {
			start_replay(restart_owner);
		}
	}

	if (check_game_session) {
		const auto sess = GameDiscoveryService::instance().current_session();
		if (sess.has_active_game() && sess.state == GameSessionState::GameRunningForeground) {
			handle_game_session_changed(sess);
		}
	}

	if (notify) {
		notify_listeners();
	}
}

void ReplayController::handle_game_session_changed(const GameSessionInfo &session)
{
	PT_ASSERT_MAIN_THREAD();
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		last_session_state_ = session.state;
	}
	switch (session.state) {
	case GameSessionState::GameRunningForeground: {
		cancel_scheduled_stop();

		if (!is_auto_replay_enabled()) {
			return;
		}

		if (user_interrupted_session_) {
			Logger::debug("Manual override: user previously stopped buffer during this session. Auto-start withheld.");
			return;
		}

		if (state_ != ReplayState::Buffering && state_ != ReplayState::Starting && state_ != ReplayState::ExternallyControlled) {
			Logger::info("GameDiscovery event: GameRunningForeground ('" + session.identity.game_name +
			             "'). Auto-starting Replay Buffer...");
			start_replay(ReplayOwnership::PlayTapeAuto);
		}
		break;
	}

	case GameSessionState::GameRunningBackground:
		cancel_scheduled_stop();
		Logger::debug("GameDiscovery event: GameRunningBackground. Active buffer retained during Alt+Tab.");
		break;

	case GameSessionState::GameExited: {
		// R-3: also handle exit while Saving (stop is deferred until SAVED by stop_replay)
		// and while Starting (ownership is only assigned on STARTED, so use the pending flags).
		if (state_ != ReplayState::Buffering && state_ != ReplayState::Starting && state_ != ReplayState::Saving) {
			user_interrupted_session_ = false;
			return;
		}

		const bool auto_owned = ownership_ == ReplayOwnership::PlayTapeAuto ||
					(state_ == ReplayState::Starting && pending_playtape_start_.load() &&
					 !pending_playtape_manual_start_.load());

		// R-07: "save a clip when the game ends" for a buffer PlayTape owns. The stop below is
		// queued by stop_replay() while Saving and runs after REPLAY_BUFFER_SAVED.
		const bool playtape_owned = ownership_ == ReplayOwnership::PlayTapeAuto ||
					    ownership_ == ReplayOwnership::PlayTapeManual;
		if (Config::instance().data().auto_save_on_game_exit && playtape_owned &&
		    state_ == ReplayState::Buffering) {
			Logger::info("Game session ended. Auto-saving replay before stopping (auto_save_on_game_exit).");
			RequestSaveReplay("game_exit");
		}

		if (!auto_owned) {
			Logger::info("Game session ended, but buffer is externally controlled. Leaving active.");
			user_interrupted_session_ = false;
			return;
		}

		uint32_t grace = Config::instance().data().replay_grace_period_seconds;
		if (grace > 0) {
			schedule_stop_grace_period(grace);
		} else {
			Logger::info("Game session ended. Stopping auto Replay Buffer (grace period: 0s)...");
			stop_replay(false);
		}

		user_interrupted_session_ = false;
		break;
	}

	case GameSessionState::NotRunning:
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

void ReplayController::on_save_timeout(uint64_t generation)
{
	bool perform_stop = false;
	bool perform_stop_forced = false;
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

		set_state(ownership_ == ReplayOwnership::ExternalOrUser ? ReplayState::ExternallyControlled
									  : ReplayState::Buffering);
		if (deferred_stop_queued_) {
			deferred_stop_queued_ = false;
			perform_stop_forced = deferred_stop_user_forced_;
			perform_stop = true;
		}
	}
	notify_listeners();
	report_save_error();
	if (perform_stop) {
		stop_replay(perform_stop_forced);
	}
}

uint32_t ReplayController::clamp_buffer_length(uint32_t seconds)
{
	return std::clamp<uint32_t>(seconds, 5, 3600);
}

uint32_t ReplayController::deferred_buffer_length() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return deferred_buffer_length_;
}

uint32_t ReplayController::last_applied_buffer_length() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return last_applied_buffer_length_;
}

ReplayController::BufferLengthResult ReplayController::apply_buffer_length(uint32_t seconds)
{
	seconds = clamp_buffer_length(seconds);

	std::lock_guard<std::recursive_mutex> lock(mutex_);
	const bool buffer_busy = state_ == ReplayState::Starting || state_ == ReplayState::Buffering ||
				 state_ == ReplayState::Saving || state_ == ReplayState::Stopping ||
				 state_ == ReplayState::ExternallyControlled;
	if (buffer_busy) {
		deferred_buffer_length_ = seconds;
		Logger::info("ReplayController: Replay buffer is active, deferring length change to " +
			     std::to_string(seconds) + "s until it stops.");
		return BufferLengthResult::Deferred;
	}

	deferred_buffer_length_ = 0;
	write_buffer_length_to_obs(seconds);
	return BufferLengthResult::Applied;
}

void ReplayController::write_buffer_length_to_obs(uint32_t seconds)
{
	last_applied_buffer_length_ = seconds;
	if (test_mode_) {
		return;
	}

	// OBS config and outputs must be touched on the main (UI) thread; callers may be on a
	// discovery / hotkey thread.
	QMetaObject::invokeMethod(
		qApp,
		[seconds]() {
			config_t *cfg = obs_frontend_get_profile_config();
			if (!cfg) {
				Logger::warning("ReplayController: no OBS profile config, cannot apply buffer length.");
				return;
			}

			const uint32_t width = static_cast<uint32_t>(config_get_uint(cfg, "Video", "OutputCX"));
			const uint32_t height = static_cast<uint32_t>(config_get_uint(cfg, "Video", "OutputCY"));
			const uint32_t fps = static_cast<uint32_t>(config_get_uint(cfg, "Video", "FPSNum"));
			const uint32_t bitrate = static_cast<uint32_t>(config_get_uint(cfg, "SimpleOutput", "VBitrate"));
			const bool cbr = std::string(config_get_string(cfg, "SimpleOutput", "RecQuality")
							     ? config_get_string(cfg, "SimpleOutput", "RecQuality")
							     : "") == "Stream";
			const uint32_t memory_mb = playtape::logic::calculate_recommended_replay_memory_mb(
				seconds, cbr ? bitrate : 0,
				cbr ? core::RateControlMode::CBR : core::RateControlMode::CQP, width ? width : 1920,
				height ? height : 1080, fps ? fps : 60);

			config_set_uint(cfg, "SimpleOutput", "RecRBTime", seconds);
			config_set_uint(cfg, "SimpleOutput", "RecRBSize", memory_mb);
			config_set_uint(cfg, "AdvOut", "RecRBTime", seconds);
			config_set_uint(cfg, "AdvOut", "RecRBSize", memory_mb);
			config_save(cfg);

			if (QWidget *main_window = static_cast<QWidget *>(obs_frontend_get_main_window())) {
				QMetaObject::invokeMethod(main_window, "ResetOutputs");
			}
			Logger::info("ReplayController: applied replay buffer length " + std::to_string(seconds) +
				     "s (" + std::to_string(memory_mb) + " MB).");
		},
		Qt::QueuedConnection);
}

} // namespace playtape
