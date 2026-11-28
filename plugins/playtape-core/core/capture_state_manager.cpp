#include "capture_state_manager.hpp"
#include "core_text.hpp"
#include "game_profile_manager.hpp"
#include "game_discovery_service.hpp"
#include "replay_controller.hpp"
#include "config.hpp"
#include "logger.hpp"
#include "notification_manager.hpp"
#include "window_string.hpp"
#include "main_thread.hpp"

#include "playtape/logic/capture_source_plan.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <obs.h>
#include <util/platform.h>
#include <util/dstr.h>

#include <QCoreApplication>
#include <QTimer>

#include <algorithm>
#include <chrono>
#include <cstring>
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

std::string format_window_string(const GameIdentity &identity)
{
	// OBS window string "title:class:exe" with OBS field encoding (C-02). With an empty
	// title/class OBS matches on the exe (priority = WINDOW_PRIORITY_EXE).
	return format_obs_window_string(identity.window_title, identity.window_class, identity.exe_name);
}

// C-03: PlayTape may only modify sources it created. The private settings flag covers
// the current session; the name prefixes are the persisted marker (OBS does not save
// private settings in the scene collection) and also adopt sources from older versions.
constexpr const char *kManagedPrivateKey = "playtape_managed";

bool is_playtape_managed_source(obs_source_t *source)
{
	if (!source) {
		return false;
	}

	obs_data_t *priv = obs_source_get_private_settings(source);
	if (priv) {
		const bool managed = obs_data_get_bool(priv, kManagedPrivateKey);
		obs_data_release(priv);
		if (managed) {
			return true;
		}
	}

	const char *name = obs_source_get_name(source);
	if (!name) {
		return false;
	}
	return strncmp(name, "Gra: ", 5) == 0 || strncmp(name, "Okno: ", 6) == 0 || strncmp(name, "Ekran: ", 7) == 0;
}

void mark_playtape_managed(obs_source_t *source)
{
	if (!source) {
		return;
	}
	obs_data_t *priv = obs_source_get_private_settings(source);
	if (priv) {
		obs_data_set_bool(priv, kManagedPrivateKey, true);
		obs_data_release(priv);
	}
}

// Returns a new reference (release with obs_source_release). Prefers the profile scene;
// the current scene is only a fallback for callers without a profile.
obs_source_t *get_profile_scene_source(const std::string &scene_name)
{
	if (!scene_name.empty()) {
		obs_source_t *source = obs_get_source_by_name(scene_name.c_str());
		if (source) {
			return source;
		}
	}
	return obs_frontend_get_current_scene();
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

	if (!test_mode_ && obs_initialized() && current_session_state_ == GameSessionState::GameRunningForeground) {
		obs_source_t *scene_source = get_profile_scene_source(current_profile_.scene_name);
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
			obs_source_t *scene_source = get_profile_scene_source(current_profile_.scene_name);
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
		obs_source_t *scene_source = get_profile_scene_source(current_profile_.scene_name);
		if (scene_source) {
			obs_scene_t *scene = obs_scene_from_source(scene_source);
			if (scene) {
				obs_sceneitem_t *item = nullptr;
				// Search our own capture source item (C-03: never touch user sources)
				obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *i, void *param) {
					obs_source_t *s = obs_sceneitem_get_source(i);
					if (s) {
						const char *id = obs_source_get_id(s);
						if (id && logic::is_capture_source_id(id) && is_playtape_managed_source(s)) {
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
			should_notify = update_state_internal(CaptureState::Preparing, core_text("PlayTape.Capture.Connecting", "Nawiązywanie połączenia z grą..."), notify_status);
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

		// C-04: frame-size polling only while the game is in front.
		if (!test_mode_) {
			start_frame_timer();
		}

		tick();
		break;
	}

	case GameSessionState::GameRunningBackground: {
		stop_frame_timer();
		CaptureStatus notify_status;
		bool should_notify = false;
		{
			std::lock_guard<std::recursive_mutex> lock(mutex_);
			should_notify = update_state_internal(CaptureState::TemporarilyUnavailable, core_text("PlayTape.Capture.Background", "Gra w tle (Alt+Tab)"), notify_status);
		}
		if (should_notify) {
			notify_listeners(notify_status);
		}
		break;
	}

	case GameSessionState::GameExited:
	case GameSessionState::NotRunning: {
		stop_frame_timer();
		unwatch_capture_source();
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
			should_notify = update_state_internal(CaptureState::Stopped, core_text("PlayTape.Capture.GameClosed", "Gra została zamknięta"), notify_status);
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

	// Find the capture item PlayTape may manage. Foreign capture sources in this scene
	// are reported but never modified or removed (C-03).
	std::vector<std::pair<obs_sceneitem_t *, logic::CaptureSourceEntry>> capture_items;
	obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *i, void *param) {
		auto *items = static_cast<std::vector<std::pair<obs_sceneitem_t *, logic::CaptureSourceEntry>> *>(param);
		obs_source_t *s = obs_sceneitem_get_source(i);
		if (s) {
			const char *id = obs_source_get_id(s);
			if (id && logic::is_capture_source_id(id)) {
				items->push_back({i, {id, is_playtape_managed_source(s)}});
			}
		}
		return true;
	}, &capture_items);

	std::vector<logic::CaptureSourceEntry> entries;
	entries.reserve(capture_items.size());
	for (const auto &item : capture_items) {
		entries.push_back(item.second);
	}

	const logic::CaptureSourcePlan plan = logic::plan_capture_source(entries, target_id);
	if (plan.foreign_capture_sources > 0) {
		Logger::info("Scene '" + profile.scene_name + "' also contains " +
			     std::to_string(plan.foreign_capture_sources) +
			     " capture source(s) not managed by PlayTape; leaving them untouched.");
	}

	obs_sceneitem_t *existing_item = plan.managed_index >= 0 ? capture_items[static_cast<size_t>(plan.managed_index)].first : nullptr;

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
			if (plan.action == logic::CaptureSourcePlan::Action::Reuse) {
				// Same kind: just update settings
				mark_playtape_managed(existing_src);
				watch_capture_source(existing_src);
				obs_source_update(existing_src, settings);
				obs_data_release(settings);
				return true;
			}
			// Different kind: remove only our own item and add the new one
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

	mark_playtape_managed(new_source);
	watch_capture_source(new_source);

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

	const logic::FitTransform fit = logic::compute_fit_transform(mode, canvas_w, canvas_h, src_w, src_h);
	if (!fit.apply) {
		return;
	}

	vec2 pos = {fit.pos_x, fit.pos_y};
	vec2 scale = {fit.scale_x, fit.scale_y};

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
			should_notify = update_state_internal(CaptureState::NotDetected, core_text("PlayTape.Capture.WaitingForGame", "Oczekiwanie na uruchomienie gry"), notify_status);
		} else if (current_session_state_ == GameSessionState::GameRunningBackground) {
			should_notify = update_state_internal(CaptureState::TemporarilyUnavailable, core_text("PlayTape.Capture.Background", "Gra w tle (Alt+Tab)"), notify_status);
		} else if (obs_initialized()) {
			obs_source_t *scene_source = get_profile_scene_source(current_profile_.scene_name);
			if (scene_source) {
				obs_scene_t *scene = obs_scene_from_source(scene_source);
				if (scene) {
					obs_sceneitem_t *capture_item = nullptr;
					obs_scene_enum_items(scene, [](obs_scene_t *, obs_sceneitem_t *i, void *param) {
						obs_source_t *s = obs_sceneitem_get_source(i);
						if (s) {
							const char *id = obs_source_get_id(s);
							if (id && logic::is_capture_source_id(id) &&
							    is_playtape_managed_source(s)) {
								*reinterpret_cast<obs_sceneitem_t **>(param) = i;
								return false;
							}
						}
						return true;
					}, &capture_item);

					if (!capture_item) {
						should_notify = update_state_internal(CaptureState::Preparing, core_text("PlayTape.Capture.PreparingSource", "Przygotowywanie źródła przechwytywania..."), notify_status);
					} else {
						obs_source_t *src = obs_sceneitem_get_source(capture_item);
						watch_capture_source(src);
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
								should_notify = update_state_internal(CaptureState::Preparing, core_text("PlayTape.Capture.Connecting", "Nawiązywanie połączenia z grą..."), notify_status);
							} else {
								std::string msg;
								if (status_.method == CaptureMethod::GameCapture &&
								    (current_identity_.exe_name == "cs2.exe" || current_identity_.extra_id == "730")) {
									msg = core_text("PlayTape.Capture.Cs2NoFrames", "Counter-Strike 2: jeśli Game Capture nie przesyła klatek (tryb zaufany VAC), przełącz na Window Capture (WGC).");
								} else if (status_.method == CaptureMethod::GameCapture) {
									msg = core_text("PlayTape.Capture.NoFramesAntiCheat", "Brak klatek wideo z gry (blokada antycheat lub tryb pełnoekranowy). Wypróbuj Window Capture.");
								} else {
									msg = core_text("PlayTape.Capture.NoFramesMinimized", "Brak klatek wideo z gry. Upewnij się, że okno gry nie jest zminimalizowane.");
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
	// N-02: losing a capture that was working is worth a notification; a game that never hooked
	// (or a normal exit) is not.
	if (state == CaptureState::Capturing) {
		had_capture_this_session_ = true;
	} else if (state == CaptureState::Stopped || state == CaptureState::NotDetected) {
		had_capture_this_session_ = false;
	} else if (state == CaptureState::CaptureFailed && status_.state != CaptureState::CaptureFailed &&
		   had_capture_this_session_) {
		const int64_t now = current_epoch_seconds();
		if (now - last_capture_lost_notify_s_ >= 60) {
			last_capture_lost_notify_s_ = now;
			const std::string game = current_identity_.game_name.empty() ? current_identity_.exe_name
										   : current_identity_.game_name;
			post_to_main([game]() { NotificationManager::instance().notify_capture_lost(game); });
		}
	}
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
