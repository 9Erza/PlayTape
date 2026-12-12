#pragma once

#include "game_profile.hpp"
#include "game_identity.hpp"
#include "game_session.hpp"
#include "replay_models.hpp"

#include <obs.h>
#include <string>
#include <mutex>
#include <functional>
#include <unordered_map>
#include <atomic>
#include <cstdint>

class QTimer;

namespace playtape::core {

enum class CaptureState {
	NotDetected = 0,           // No game running
	Detected = 1,              // Game process & window recognized
	Preparing = 2,             // Hooking or initializing capture source
	Capturing = 3,             // Video frames actively acquired (width > 0, height > 0)
	TemporarilyUnavailable = 4,// Minimized or in background (Alt+Tab)
	CaptureFailed = 5,         // Anti-cheat blocked hook or window lost
	Stopped = 6                // Capture stopped / session ended
};

inline const char *capture_state_to_string(CaptureState state)
{
	switch (state) {
	case CaptureState::NotDetected:
		return "NotDetected";
	case CaptureState::Detected:
		return "Detected";
	case CaptureState::Preparing:
		return "Preparing";
	case CaptureState::Capturing:
		return "Capturing";
	case CaptureState::TemporarilyUnavailable:
		return "TemporarilyUnavailable";
	case CaptureState::CaptureFailed:
		return "CaptureFailed";
	case CaptureState::Stopped:
		return "Stopped";
	default:
		return "Unknown";
	}
}

inline const char *capture_state_to_locale_key(CaptureState state)
{
	switch (state) {
	case CaptureState::NotDetected:
		return "PlayTape.CaptureState.NotDetected";
	case CaptureState::Detected:
		return "PlayTape.CaptureState.Detected";
	case CaptureState::Preparing:
		return "PlayTape.CaptureState.Preparing";
	case CaptureState::Capturing:
		return "PlayTape.CaptureState.Capturing";
	case CaptureState::TemporarilyUnavailable:
		return "PlayTape.CaptureState.TemporarilyUnavailable";
	case CaptureState::CaptureFailed:
		return "PlayTape.CaptureState.CaptureFailed";
	case CaptureState::Stopped:
		return "PlayTape.CaptureState.Stopped";
	default:
		return "PlayTape.CaptureState.NotDetected";
	}
}

struct CaptureStatus {
	CaptureState state = CaptureState::NotDetected;
	CaptureMethod method = CaptureMethod::GameCapture;
	AspectRatioMode aspect_mode = AspectRatioMode::Fit;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t fps = 60;
	std::string source_name;
	std::string scene_name;
	std::string diagnostic_message;
	bool is_hooked = false;          // Native hook/connection active
	bool has_active_frames = false;  // Active video frame flow verified (width & height > 0)
	uint64_t last_frame_ts = 0;      // Timestamp of last verified frame
	uint32_t retry_count = 0;
	int64_t last_status_change_epoch = 0;
};

using CaptureStateCallback = std::function<void(const CaptureStatus &status)>;

// Threading (R-04): call public methods from the Qt main thread only; see core/main_thread.hpp.
class CaptureStateManager {
public:
	static CaptureStateManager &instance();

	bool initialize();
	void shutdown();

	bool is_initialized() const { return initialized_.load(); }

	// Current status query
	CaptureStatus status() const;
	CaptureState state() const;
	CaptureMethod active_method() const;

	// Method & Mode updates
	void set_preferred_method(CaptureMethod method);
	void set_aspect_ratio_mode(AspectRatioMode mode);

	// Periodic inspection tick (called by UI timer or service tick)
	void tick();

	// Session / Game event handlers
	void handle_game_session_changed(const GameSessionInfo &session);
	void handle_profile_changed(const GameProfile &profile);

	// Scene & Source synchronization
	bool ensure_capture_source_in_scene(obs_scene_t *scene, const GameProfile &profile, const GameIdentity &identity);
	void apply_aspect_ratio_transform(obs_sceneitem_t *item, AspectRatioMode mode, uint32_t src_w, uint32_t src_h);

	// Listeners
	void add_status_listener(void *subscriber, CaptureStateCallback cb);
	void remove_status_listener(void *subscriber);

	// Test mode (bypasses direct Win32 / OBS graphics hooks)
	void set_test_mode(bool test) { test_mode_ = test; }
	bool is_test_mode() const { return test_mode_; }
	void reset_capture_lost_debounce() { last_capture_lost_notify_s_ = 0; } // tests (N-02)

	// Manual state injection for unit testing
	void inject_state(CaptureState state, uint32_t width, uint32_t height, const std::string &diag);

	// C-01: Game Capture without frames for this long falls back to Window Capture (WGC).
	static constexpr int64_t kFallbackNoFramesMs = 8000;

	// C-01: pure decision used by tick(). Fallback is allowed while the replay buffer is
	// running, but never in the middle of a save (switching sources would cut the clip).
	static bool should_fallback_to_window_capture(CaptureMethod method, bool manual_override,
						      int64_t no_frames_ms,
						      ReplaySaveOperationState save_state);

private:
	CaptureStateManager() = default;
	~CaptureStateManager() = default;
	CaptureStateManager(const CaptureStateManager &) = delete;
	CaptureStateManager &operator=(const CaptureStateManager &) = delete;

	// --- state machine (capture_state_manager.cpp) ---
	struct TickOutcome {
		bool notify = false;   // out_status changed: tell the listeners
		bool fallback = false; // switch Game Capture to Window Capture (C-01)
	};
	struct SourceFrame {
		obs_sceneitem_t *item = nullptr;
		obs_source_t *source = nullptr;
		uint32_t width = 0;
		uint32_t height = 0;
	};
	TickOutcome evaluate_tick_locked(CaptureStatus &out_status);
	TickOutcome tick_foreground_locked(CaptureStatus &out_status);
	TickOutcome tick_with_item_locked(obs_sceneitem_t *item, CaptureStatus &out_status);
	TickOutcome tick_frameless_locked(CaptureStatus &out_status);
	bool record_frames_locked(const SourceFrame &frame, CaptureStatus &out_status);
	void auto_fit_locked(const SourceFrame &frame);
	void on_game_foreground(const GameSessionInfo &session);
	void on_game_background();
	void on_game_stopped();
	void transition_to(CaptureState state, const std::string &diag);
	void reset_capture_tracking_locked();
	bool status_would_change(CaptureState state, const std::string &diag) const;
	void track_capture_session_locked(CaptureState state);
	void notify_capture_lost_locked();
	bool update_state_internal(CaptureState state, const std::string &diag, CaptureStatus &out_status);
	void apply_automatic_fallback();

	// --- OBS scene (capture_state_scene.cpp) ---
	struct NewCaptureSource {
		const char *type_id = nullptr;
		std::string name;
		std::string scene_name;
		obs_data_t *settings = nullptr; // owned by the caller
	};
	void sync_scene_source(bool fallback_to_current);
	bool reuse_capture_item(obs_sceneitem_t *item, obs_data_t *settings);
	bool reuse_or_remove_item(obs_sceneitem_t *existing, bool same_kind, obs_data_t *settings);
	bool add_capture_source(obs_scene_t *scene, const NewCaptureSource &source, AspectRatioMode mode);
	void notify_listeners(const CaptureStatus &status);

	// C-04: react to game_capture/window_capture "hooked"/"unhooked" signals and poll the
	// frame size at 1 Hz only while a game is being captured (no game -> no timer).
	void watch_capture_source(obs_source_t *source);
	void unwatch_capture_source();
	void start_frame_timer();
	void stop_frame_timer();
	static void on_capture_source_hooked(void *data, calldata_t *cd);
	static void on_capture_source_unhooked(void *data, calldata_t *cd);
	void handle_capture_source_signal(bool hooked);

	std::atomic<bool> initialized_{false};
	bool test_mode_ = false;
	// N-02: capture worked earlier in this game session, then failed -> tell the user (60 s debounce).
	bool had_capture_this_session_ = false;
	int64_t last_capture_lost_notify_s_ = 0;

	mutable std::recursive_mutex mutex_;
	CaptureStatus status_;
	GameIdentity current_identity_;
	GameProfile current_profile_;
	GameSessionState current_session_state_ = GameSessionState::NotRunning;

	mutable std::mutex listeners_mutex_;
	std::unordered_map<void *, CaptureStateCallback> listeners_;

	uint32_t last_scaled_w_ = 0;
	uint32_t last_scaled_h_ = 0;
	bool last_was_hooked_ = false;
	int64_t no_frames_since_ms_ = 0; // steady-clock ms of the first frameless tick, 0 = frames OK

	QTimer *frame_timer_ = nullptr;       // created lazily on the main thread
	obs_source_t *watched_source_ = nullptr; // owns one reference while signals are connected
};

} // namespace playtape::core
