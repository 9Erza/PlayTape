#pragma once

#include "replay_models.hpp"
#include "playtape/logic/bookmarks.hpp"
#include "game_session.hpp"

#include <obs-frontend-api.h>
#include <obs.h>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <string>
#include <functional>
#include <unordered_map>
#include <vector>

namespace playtape {

using ReplayStateCallback = std::function<void(ReplayState state, ReplayOwnership ownership, const ReplayDiagnostics &diag)>;

// Threading (R-04): call public methods from the Qt main thread only; see core/main_thread.hpp.
class ReplayController {
public:
	static ReplayController &instance();

	bool initialize();
	void shutdown();

	bool is_initialized() const { return initialized_.load(); }

	// Core Actions
	bool start_replay(ReplayOwnership initiator = ReplayOwnership::PlayTapeManual);
	bool stop_replay(bool user_forced = false);

	// Canonical Replay Save entry point (thread-safe, debounced, non-crashing)
	bool RequestSaveReplay(const std::string &trigger = "manual");
	bool save_replay(const std::string &trigger = "manual") { return RequestSaveReplay(trigger); }
	// UX-07a: save the buffer, then keep only the last `seconds` (done by the frontend after SAVED).
	bool request_short_save(int seconds)
	{
		pending_short_seconds_.store(seconds > 0 ? seconds : 0);
		const bool ok = RequestSaveReplay("hotkey_short");
		if (!ok) {
			pending_short_seconds_.store(0);
		}
		return ok;
	}
	int take_pending_short_seconds() { return pending_short_seconds_.exchange(0); }

	// UX-13: "mark the moment" hotkey. Marks live in memory only and are dropped once they are older
	// than the replay buffer. seconds_before_end_of_last_save() maps the newest mark onto the clip
	// saved last (-1 = none inside its `duration_sec`).
	void mark_moment();
	double mark_seconds_before_end_of_last_save(double duration_sec) const;
	std::vector<double> mark_ages_seconds() const; // for the capture deck tape

	// Automation control
	void toggle_auto_replay();
	void set_auto_replay_enabled(bool enabled);
	bool is_auto_replay_enabled() const;

	// State and diagnostics queries
	ReplayState state() const;
	ReplaySaveOperationState save_operation_state() const;
	ReplayOwnership ownership() const;
	ReplayDiagnostics diagnostics() const;
	SavedClipInfo last_saved_clip() const;
	// L-02: the saved file was renamed (e.g. "<game> <date>"); keep the controller in sync.
	void update_last_saved_path(const std::string &new_path) { last_saved_clip_.path = new_path; }

	// Scene & Configuration inspections
	CaptureSourceStatus check_current_scene_capture_source();
	void refresh_obs_configuration();

	// Listeners
	void add_state_listener(void *subscriber, ReplayStateCallback callback);
	void remove_state_listener(void *subscriber);

	// OBS Frontend & Game Discovery Event Handlers
	void handle_frontend_event(enum obs_frontend_event event);
	void handle_game_session_changed(const GameSessionInfo &session);

	// Replay buffer length (audit R-1). Writes SimpleOutput/AdvOut RecRBTime (+ RecRBSize) to the
	// OBS profile config and resets outputs. While the buffer is active the change is deferred
	// and applied on REPLAY_BUFFER_STOPPED.
	// Save watchdog (audit R-2): if OBS never reports REPLAY_BUFFER_SAVED, the state machine
	// would stay in Saving forever. on_save_timeout() recovers; public so tests can call it.
	static constexpr int kSaveTimeoutMs = 20000;
	uint64_t save_generation() const;
	void on_save_timeout(uint64_t generation);
	// N-01: tells the user (error sound, in-game toast, tray) that the last save failed.
	void report_save_error();

	// R-06: apply settings that need inactive outputs (video reset/output recreate). The
	// callback must only write config/settings - no ResetOutputs/ResetVideo/start. Returns
	// false when the buffer is controlled outside PlayTape (nothing is restarted).
	bool restart_with(std::function<void()> apply);

	enum class BufferLengthResult { Applied, Deferred };
	static uint32_t clamp_buffer_length(uint32_t seconds);
	BufferLengthResult apply_buffer_length(uint32_t seconds);
	uint32_t deferred_buffer_length() const;
	uint32_t last_applied_buffer_length() const;

	// Test mode (bypasses direct OBS frontend calls in headless tests)
	void set_test_mode(bool test_mode) { test_mode_ = test_mode; }
	bool is_test_mode() const { return test_mode_; }

	// Test injection hook (allows testing state transitions without UI/OBS GUI)
	void inject_obs_event(enum obs_frontend_event event);

private:
	ReplayController();
	~ReplayController();

	void set_state(ReplayState new_state);
	void notify_listeners();

	// Grace period timer proc
	void schedule_stop_grace_period(uint32_t seconds);
	void cancel_scheduled_stop();
	void on_grace_period_expired(uint64_t session_id);

	std::atomic<bool> initialized_{false};
	mutable std::recursive_mutex mutex_;

	ReplayState state_ = ReplayState::Disabled;
	ReplaySaveOperationState save_op_state_ = ReplaySaveOperationState::Idle;
	ReplayOwnership ownership_ = ReplayOwnership::None;
	ReplayDiagnostics diagnostics_;
	SavedClipInfo last_saved_clip_;

	std::atomic<bool> pending_playtape_start_{false};
	std::atomic<bool> pending_playtape_manual_start_{false};
	std::atomic<bool> save_requested_{false};
	std::atomic<int> pending_short_seconds_{0};
	logic::BookmarkLog bookmarks_;                    // UX-13, guarded by mutex_
	std::atomic<int64_t> last_save_request_ms_{0};   // wall clock of the last accepted save request
	bool user_interrupted_session_ = false;

	// Command queue / deferred stop handling
	bool deferred_stop_queued_ = false;
	bool deferred_stop_user_forced_ = false;
	uint32_t deferred_buffer_length_ = 0;
	uint32_t last_applied_buffer_length_ = 0;
	uint64_t save_generation_ = 0;

	void write_buffer_length_to_obs(uint32_t seconds);

	// R-06: restart flow state (guarded by mutex_).
	std::function<void()> restart_apply_;
	ReplayOwnership restart_ownership_ = ReplayOwnership::None;
	bool restart_pending_ = false;
	GameSessionState last_session_state_ = GameSessionState::NotRunning;

	// Grace period cancellation
	std::atomic<bool> scheduled_stop_active_{false};
	std::atomic<uint64_t> stop_session_counter_{0};

	bool test_mode_ = false;

	mutable std::recursive_mutex listeners_mutex_;
	std::unordered_map<void *, ReplayStateCallback> listeners_;
};

} // namespace playtape
