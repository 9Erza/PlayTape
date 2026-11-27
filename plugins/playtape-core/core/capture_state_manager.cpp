#include "capture_state_manager.hpp"
#include "game_profile_manager.hpp"
#include "game_discovery_service.hpp"
#include "replay_controller.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "notification_manager.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <obs.h>
#include <util/platform.h>
#include <util/dstr.h>

#include <algorithm>
#include <chrono>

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

std::string format_window_string(const GameIdentity &identity)
{
	// OBS window string format: [title]:[class]:[exe]
	std::string title = identity.window_title;
	std::string win_class = identity.window_class;
	std::string exe = identity.exe_name;

	// In OBS, colons and backslashes in title/class/exe are escaped or handled
	// If class is unknown, standard matching on [exe] works with priority=WINDOW_PRIORITY_EXE
	if (title.empty() && win_class.empty()) {
		return "::" + exe;
	}
	return title + ":" + win_class + ":" + exe;
}

} // namespace

CaptureStateManager &CaptureStateManager::instance()
{
	static CaptureStateManager s_instance;
	return s_instance;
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
	status_.diagnostic_message = "Oczekiwanie na uruchomienie gry";
	status_.last_status_change_epoch = current_epoch_seconds();

	return true;
}

void CaptureStateManager::shutdown()
{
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

	if (!test_mode_ && obs_initialized() && current_session_state_ == GameSessionState::GameRunningForeground) {
		obs_source_t *scene_source = obs_frontend_get_current_scene();
		if (scene_source) {
			if (obs_scene_t *scene = obs_scene_from_source(scene_source)) {
				ensure_capture_source_in_scene(scene, current_profile_, current_identity_);
			}
			obs_source_release(scene_source);
		}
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
		if (obs_initialized()) {
			obs_source_t *scene_source = obs_frontend_get_current_scene();
			if (scene_source) {
				obs_scene_t *scene = obs_scene_from_source(scene_source);
				if (scene) {
					ensure_capture_source_in_scene(scene, current_profile_, current_identity_);
				}
				obs_source_release(scene_source);
			}
		}
	}

	tick();
}

void CaptureStateManager::set_aspect_ratio_mode(AspectRatioMode mode)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		status_.aspect_mode = mode;
		current_profile_.aspect_ratio_mode = mode;
		current_profile_.manual_override = true;
	}

	if (!current_profile_.profile_id.empty()) {
		GameProfileManager::instance().update_aspect_ratio_mode(current_profile_.profile_id, mode);
	}

	if (obs_initialized()) {
		obs_source_t *scene_source = obs_frontend_get_current_scene();
		if (scene_source) {
			obs_scene_t *scene = obs_scene_from_source(scene_source);
			if (scene) {
				obs_sceneitem_t *item = nullptr;
				// Search capture source item
				obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *i, void *param) {
					obs_source_t *s = obs_sceneitem_get_source(i);
					if (s) {
						const char *id = obs_source_get_id(s);
						if (id && (strcmp(id, "game_capture") == 0 ||
						           strcmp(id, "window_capture") == 0 ||
						           strcmp(id, "monitor_capture") == 0)) {
							*reinterpret_cast<obs_sceneitem_t **>(param) = i;
							return false;
						}
					}
					return true;
				}, &item);

				if (item) {
					obs_source_t *src = obs_sceneitem_get_source(item);
					if (src) {
						uint32_t w = obs_source_get_width(src);
						uint32_t h = obs_source_get_height(src);
						apply_aspect_ratio_transform(item, mode, w, h);
					}
				}
			}
			obs_source_release(scene_source);
		}
	}
}

void CaptureStateManager::handle_profile_changed(const GameProfile &profile)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	current_profile_ = profile;
	status_.method = profile.capture_method;
	status_.aspect_mode = profile.aspect_ratio_mode;
	status_.scene_name = profile.scene_name;
}

void CaptureStateManager::handle_game_session_changed(const GameSessionInfo &session)
{
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		current_session_state_ = session.state;
	}

	switch (session.state) {
	case GameSessionState::GameRunningForeground: {
		{
			std::lock_guard<std::recursive_mutex> lock(mutex_);
			current_identity_ = session.identity;
		}

		// Resolve or create profile for detected game
		GameProfile profile = GameProfileManager::instance().get_or_create_profile_for_game(session.identity);

		// Check pin status of currently active profile
		std::string active_id = GameProfileManager::instance().active_profile_id();
		bool is_pinned = GameProfileManager::instance().is_profile_pinned(active_id);

		if (is_pinned && active_id != profile.profile_id) {
			Logger::info("Active profile '" + active_id + "' is pinned. Retaining pinned profile instead of auto-switching to '" + profile.game_name + "'.");
			auto pinned_prof = GameProfileManager::instance().find_profile(active_id);
			if (pinned_prof) {
				profile = *pinned_prof;
			}
		} else {
			// Switch profile if changed
			if (active_id != profile.profile_id) {
				Logger::info("Auto-switching to game profile: '" + profile.profile_id + "' (" + profile.game_name + ")");
				GameProfileManager::instance().apply_profile(profile.profile_id);
				// Priority: game profile length > global setting. Deferred by the
				// controller while the replay buffer is active.
				if (profile.replay_seconds > 0 &&
				    profile.replay_seconds != Config::instance().data().replay_buffer_seconds) {
					ReplayController::instance().apply_buffer_length(profile.replay_seconds);
				}
			}
		}

		CaptureStatus notify_status;
		bool should_notify = false;
		{
			std::lock_guard<std::recursive_mutex> lock(mutex_);
			current_profile_ = profile;
			status_.method = profile.capture_method;
			status_.aspect_mode = profile.aspect_ratio_mode;
			status_.scene_name = profile.scene_name;
			status_.retry_count = 0;
			should_notify = update_state_internal(CaptureState::Preparing, "Nawiązywanie połączenia z grą...", notify_status);
		}
		if (should_notify) {
			notify_listeners(notify_status);
		}

		// Ensure native capture source in scene
		if (obs_initialized()) {
			obs_source_t *scene_source = obs_get_source_by_name(profile.scene_name.c_str());
			if (scene_source) {
				obs_scene_t *scene = obs_scene_from_source(scene_source);
				if (scene) {
					ensure_capture_source_in_scene(scene, profile, session.identity);
				}
				obs_source_release(scene_source);
			}
		}

		tick();
		break;
	}

	case GameSessionState::GameRunningBackground: {
		CaptureStatus notify_status;
		bool should_notify = false;
		{
			std::lock_guard<std::recursive_mutex> lock(mutex_);
			should_notify = update_state_internal(CaptureState::TemporarilyUnavailable, "Gra w tle (Alt+Tab)", notify_status);
		}
		if (should_notify) {
			notify_listeners(notify_status);
		}
		break;
	}

	case GameSessionState::GameExited:
	case GameSessionState::NotRunning: {
		CaptureStatus notify_status;
		bool should_notify = false;
		{
			std::lock_guard<std::recursive_mutex> lock(mutex_);
			status_.width = 0;
			status_.height = 0;
			status_.is_hooked = false;
			status_.retry_count = 0;
			last_was_hooked_ = false;
			last_scaled_w_ = 0;
			last_scaled_h_ = 0;
			should_notify = update_state_internal(CaptureState::Stopped, "Gra została zamknięta", notify_status);
		}
		if (should_notify) {
			notify_listeners(notify_status);
		}
		break;
	}
	}
}

bool CaptureStateManager::ensure_capture_source_in_scene(obs_scene_t *scene,
                                                        const GameProfile &profile,
                                                        const GameIdentity &identity)
{
	if (!scene || !obs_initialized()) {
		return false;
	}

	const char *target_id = nullptr;
	std::string source_name_prefix;
	switch (profile.capture_method) {
	case CaptureMethod::GameCapture:
		target_id = "game_capture";
		source_name_prefix = "Gra: ";
		break;
	case CaptureMethod::WindowCapture:
		target_id = "window_capture";
		source_name_prefix = "Okno: ";
		break;
	case CaptureMethod::DisplayCapture:
		target_id = "monitor_capture";
		source_name_prefix = "Ekran: ";
		break;
	}

	std::string window_str = format_window_string(identity);
	std::string source_name = source_name_prefix + (profile.game_name.empty() ? identity.exe_name : profile.game_name);

	// Find existing capture item in this scene
	obs_sceneitem_t *existing_item = nullptr;
	obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *i, void *param) {
		obs_source_t *s = obs_sceneitem_get_source(i);
		if (s) {
			const char *id = obs_source_get_id(s);
			if (id && (strcmp(id, "game_capture") == 0 ||
			           strcmp(id, "window_capture") == 0 ||
			           strcmp(id, "monitor_capture") == 0)) {
				*reinterpret_cast<obs_sceneitem_t **>(param) = i;
				return false;
			}
		}
		return true;
	}, &existing_item);

	obs_data_t *settings = obs_data_create();

	if (profile.capture_method == CaptureMethod::GameCapture) {
		obs_data_set_string(settings, "capture_mode", "window");
		obs_data_set_string(settings, "window", window_str.c_str());
		obs_data_set_int(settings, "priority", 2); // WINDOW_PRIORITY_EXE
		obs_data_set_bool(settings, "anti_cheat_hook", true);
		obs_data_set_bool(settings, "capture_cursor", true);
		obs_data_set_int(settings, "hook_rate", 1); // Normal hook rate
	} else if (profile.capture_method == CaptureMethod::WindowCapture) {
		obs_data_set_string(settings, "window", window_str.c_str());
		obs_data_set_int(settings, "priority", 2); // WINDOW_PRIORITY_EXE
		obs_data_set_int(settings, "method", 2);   // METHOD_WGC (Windows Graphics Capture)
		obs_data_set_bool(settings, "cursor", true);
		obs_data_set_bool(settings, "client_area", true);
		obs_data_set_bool(settings, "compatibility", false);
	}

	if (existing_item) {
		obs_source_t *existing_src = obs_sceneitem_get_source(existing_item);
		if (existing_src) {
			const char *cur_id = obs_source_get_id(existing_src);
			if (cur_id && strcmp(cur_id, target_id) == 0) {
				// Same kind: just update settings
				obs_source_update(existing_src, settings);
				obs_data_release(settings);
				return true;
			}
			// Different kind: remove old item and add new
			obs_sceneitem_remove(existing_item);
		}
	}

	// Create new native source
	obs_source_t *new_source = obs_source_create(target_id, source_name.c_str(), settings, nullptr);
	obs_data_release(settings);

	if (!new_source) {
		Logger::error("Failed to create OBS source '" + std::string(target_id) + "' for '" + source_name + "'");
		return false;
	}

	obs_sceneitem_t *new_item = obs_scene_add(scene, new_source);
	if (new_item) {
		// Move capture item to bottom layer of scene
		obs_sceneitem_set_order(new_item, OBS_ORDER_MOVE_BOTTOM);
		obs_video_info ovi;
		uint32_t init_w = 1920, init_h = 1080;
		if (obs_get_video_info(&ovi) && ovi.base_width > 0 && ovi.base_height > 0) {
			init_w = ovi.base_width;
			init_h = ovi.base_height;
		}
		apply_aspect_ratio_transform(new_item, profile.aspect_ratio_mode, init_w, init_h);
	}

	obs_source_release(new_source);
	Logger::info("Configured native capture source '" + source_name + "' (" + target_id + ") in scene '" + profile.scene_name + "'");
	return true;
}

void CaptureStateManager::apply_aspect_ratio_transform(obs_sceneitem_t *item,
                                                      AspectRatioMode mode,
                                                      uint32_t src_w,
                                                      uint32_t src_h)
{
	if (!item) {
		return;
	}

	if (mode == AspectRatioMode::Manual) {
		// User has manual control over transform, do not overwrite
		return;
	}

	float canvas_w = 1920.0f;
	float canvas_h = 1080.0f;

	if (obs_initialized()) {
		obs_video_info ovi;
		if (obs_get_video_info(&ovi)) {
			canvas_w = static_cast<float>(ovi.base_width);
			canvas_h = static_cast<float>(ovi.base_height);
		}
	}

	if (src_w == 0) src_w = static_cast<uint32_t>(canvas_w);
	if (src_h == 0) src_h = static_cast<uint32_t>(canvas_h);

	vec2 pos = {0.0f, 0.0f};
	vec2 scale = {1.0f, 1.0f};

	// Apply crop if configured
	if (current_profile_.crop_left > 0 || current_profile_.crop_top > 0 ||
	    current_profile_.crop_right > 0 || current_profile_.crop_bottom > 0) {
		struct obs_sceneitem_crop crop = {
			current_profile_.crop_left,
			current_profile_.crop_top,
			current_profile_.crop_right,
			current_profile_.crop_bottom
		};
		obs_sceneitem_set_crop(item, &crop);
		float eff_w = static_cast<float>(src_w) - static_cast<float>(crop.left + crop.right);
		float eff_h = static_cast<float>(src_h) - static_cast<float>(crop.top + crop.bottom);
		if (eff_w > 0.0f) src_w = static_cast<uint32_t>(eff_w);
		if (eff_h > 0.0f) src_h = static_cast<uint32_t>(eff_h);
	} else {
		struct obs_sceneitem_crop crop = {0, 0, 0, 0};
		obs_sceneitem_set_crop(item, &crop);
	}

	switch (mode) {
	case AspectRatioMode::Fit: {
		// Keep aspect ratio with pillarbox/letterbox
		float s = std::min(canvas_w / static_cast<float>(src_w), canvas_h / static_cast<float>(src_h));
		scale.x = s;
		scale.y = s;
		float scaled_w = static_cast<float>(src_w) * s;
		float scaled_h = static_cast<float>(src_h) * s;
		pos.x = (canvas_w - scaled_w) * 0.5f;
		pos.y = (canvas_h - scaled_h) * 0.5f;
		break;
	}
	case AspectRatioMode::Fill: {
		// Uniform scale to fill canvas completely (crop excess)
		float s = std::max(canvas_w / static_cast<float>(src_w), canvas_h / static_cast<float>(src_h));
		scale.x = s;
		scale.y = s;
		float scaled_w = static_cast<float>(src_w) * s;
		float scaled_h = static_cast<float>(src_h) * s;
		pos.x = (canvas_w - scaled_w) * 0.5f;
		pos.y = (canvas_h - scaled_h) * 0.5f;
		break;
	}
	case AspectRatioMode::Stretch: {
		// Stretch to full canvas dimensions (independent X/Y, perfect for 4:3 stretched)
		scale.x = canvas_w / static_cast<float>(src_w);
		scale.y = canvas_h / static_cast<float>(src_h);
		pos.x = 0.0f;
		pos.y = 0.0f;
		break;
	}
	case AspectRatioMode::Manual:
		return;
	}

	obs_sceneitem_set_bounds_type(item, OBS_BOUNDS_NONE);
	obs_sceneitem_set_pos(item, &pos);
	obs_sceneitem_set_scale(item, &scale);
	obs_frontend_save();
}

void CaptureStateManager::tick()
{
	if (test_mode_) {
		return;
	}

	CaptureStatus notify_status;
	bool should_notify = false;

	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);

		if (current_session_state_ != GameSessionState::GameRunningForeground) {
			no_frames_since_ms_ = 0; // only count frameless time while the game is in front
		}

		if (current_session_state_ == GameSessionState::NotRunning ||
		    current_session_state_ == GameSessionState::GameExited) {
			should_notify = update_state_internal(CaptureState::NotDetected, "Oczekiwanie na uruchomienie gry", notify_status);
		} else if (current_session_state_ == GameSessionState::GameRunningBackground) {
			should_notify = update_state_internal(CaptureState::TemporarilyUnavailable, "Gra w tle (Alt+Tab)", notify_status);
		} else if (obs_initialized()) {
			obs_source_t *scene_source = obs_frontend_get_current_scene();
			if (scene_source) {
				obs_scene_t *scene = obs_scene_from_source(scene_source);
				if (scene) {
					obs_sceneitem_t *capture_item = nullptr;
					obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *i, void *param) {
						obs_source_t *s = obs_sceneitem_get_source(i);
						if (s) {
							const char *id = obs_source_get_id(s);
							if (id && (strcmp(id, "game_capture") == 0 ||
							           strcmp(id, "window_capture") == 0 ||
							           strcmp(id, "monitor_capture") == 0)) {
								*reinterpret_cast<obs_sceneitem_t **>(param) = i;
								return false;
							}
						}
						return true;
					}, &capture_item);

					if (!capture_item) {
						should_notify = update_state_internal(CaptureState::Preparing, "Przygotowywanie źródła przechwytywania...", notify_status);
					} else {
						obs_source_t *src = obs_sceneitem_get_source(capture_item);
						uint32_t w = obs_source_get_width(src);
						uint32_t h = obs_source_get_height(src);

						if (w > 0 && h > 0) {
							// Active frames acquired
							no_frames_since_ms_ = 0;
							status_.width = w;
							status_.height = h;
							status_.retry_count = 0;
							status_.is_hooked = true;
							status_.has_active_frames = true;
							status_.last_frame_ts = static_cast<uint64_t>(current_epoch_seconds());
							status_.source_name = obs_source_get_name(src);

							// P0-2 B: Dynamic Game Source Auto-Fit to OBS Canvas
							// Automatically calculate scale and center position when game dimensions change or on first hook
							if (status_.aspect_mode != AspectRatioMode::Manual && current_profile_.auto_fit_mode) {
								if (last_scaled_w_ != w || last_scaled_h_ != h || !last_was_hooked_) {
									apply_aspect_ratio_transform(capture_item, status_.aspect_mode, w, h);
									last_scaled_w_ = w;
									last_scaled_h_ = h;
									last_was_hooked_ = true;
									Logger::info("CaptureStateManager: Auto-fitted game source (" +
									             std::to_string(w) + "x" + std::to_string(h) + ") with mode: " +
									             aspect_ratio_mode_to_string(status_.aspect_mode));
								}
							}

							std::string method_str = (status_.method == CaptureMethod::WindowCapture) ? "WGC" : "Hook";
							should_notify = update_state_internal(CaptureState::Capturing,
							                 "Przechwytywanie aktywne: " + std::to_string(w) + "x" + std::to_string(h) + " (" + method_str + ")", notify_status);
						} else {
							// No frames yet
							status_.retry_count++;
							status_.has_active_frames = false;
							status_.is_hooked = false;
							last_was_hooked_ = false;
							last_scaled_w_ = 0;
							last_scaled_h_ = 0;

							// C-01: time-based fallback to Window Capture (tick rate depends on the UI
							// timer). Allowed while buffering, never during a save.
							const int64_t now_ms = steady_now_ms();
							if (no_frames_since_ms_ == 0) {
								no_frames_since_ms_ = now_ms;
							}
							if (should_fallback_to_window_capture(
								    status_.method, current_profile_.manual_override,
								    now_ms - no_frames_since_ms_,
								    ReplayController::instance().save_operation_state())) {
								obs_source_release(scene_source);
								apply_automatic_fallback();
								return;
							}

							if (status_.retry_count <= 6) { // ~3 seconds grace
								should_notify = update_state_internal(CaptureState::Preparing, "Nawiązywanie połączenia z grą...", notify_status);
							} else {
								std::string msg;
								if (status_.method == CaptureMethod::GameCapture &&
								    (current_identity_.exe_name == "cs2.exe" || current_identity_.extra_id == "730")) {
									msg = "Counter-Strike 2: jeśli Game Capture nie przesyła klatek (tryb zaufany VAC), przełącz na Window Capture (WGC).";
								} else if (status_.method == CaptureMethod::GameCapture) {
									msg = "Brak klatek wideo z gry (blokada antycheat lub tryb pełnoekranowy). Wypróbuj Window Capture.";
								} else {
									msg = "Brak klatek wideo z gry. Upewnij się, że okno gry nie jest zminimalizowane.";
								}
								should_notify = update_state_internal(CaptureState::CaptureFailed, msg, notify_status);
							}
						}
					}
				}
				obs_source_release(scene_source);
			}
		}
	}

	if (should_notify) {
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

bool CaptureStateManager::update_state_internal(CaptureState state, const std::string &diag, CaptureStatus &out_status)
{
	if (status_.state != state || (!diag.empty() && status_.diagnostic_message != diag)) {
		status_.state = state;
		if (!diag.empty()) {
			status_.diagnostic_message = diag;
		}
		status_.last_status_change_epoch = current_epoch_seconds();
		out_status = status_;
		return true;
	}
	return false;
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
