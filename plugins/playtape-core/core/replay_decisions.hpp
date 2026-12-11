#pragma once

// Pure decisions of ReplayController (no OBS, no Qt): which states count as "buffer running", when
// a save request is refused, what happens when a game exits, how a settings restart continues.
// Unit-tested in tests/test_replay_decisions.cpp; the controller only applies the result.

#include "game_session.hpp"
#include "replay_models.hpp"

#include <string_view>

namespace playtape {

// The buffer runs, is starting, or an outside owner controls it ("already active" for start requests).
bool is_active_or_starting(ReplayState state);
// Any state in which a length change must wait for the buffer to stop.
bool is_buffer_busy(ReplayState state);
// Nothing to stop.
bool is_stopped_like(ReplayState state);
// Settings can be applied at once (no running buffer to restart).
bool can_apply_settings_now(ReplayState state);

// What OBS calls a running buffer PlayTape no longer sees: report Idle/Disabled instead.
bool buffer_vanished(ReplayState state, bool obs_buffer_active);
ReplayState resting_state(bool auto_replay_enabled);
// The state after a save finished (or timed out): back to buffering, or externally controlled.
ReplayState state_after_save(ReplayOwnership ownership);
ReplayOwnership ownership_for_started_buffer(bool playtape_start_pending, bool manual_start);

// --- save requests (RequestSaveReplay) ---
constexpr double kMinFreeDiskGb = 0.25; // below this a save would risk a full-disk write
bool is_save_debounced(ReplaySaveOperationState save_state, bool save_requested);
bool buffer_allows_save(bool obs_buffer_active, ReplayState state);
bool disk_too_low(double free_gb); // free_gb <= 0 means "unknown"

// --- settings restart (restart_with) ---
enum class RestartAdmission { ApplyNow, RefusedExternal, AlreadyPending, StopFirst };
RestartAdmission admit_restart(ReplayState state, ReplayOwnership ownership, bool restart_pending);
// After the stop for a settings restart: start the buffer again?
bool restart_should_start(ReplayOwnership previous_owner, GameSessionState last_session);

// --- game session end ---
enum class ExitStop { None, Immediate, AfterGrace };

struct GameExitInput {
	ReplayState state = ReplayState::Idle;
	ReplayOwnership ownership = ReplayOwnership::None;
	bool auto_start_pending = false; // PlayTape's automatic start is waiting for STARTED
	bool auto_save_on_exit = false;
	unsigned grace_seconds = 0;
};

struct GameExitPlan {
	bool buffer_active = false; // false: nothing was running, nothing to do
	bool save_first = false;    // R-07: save a clip before stopping
	ExitStop stop = ExitStop::None;
};

GameExitPlan plan_game_exit(const GameExitInput &input);

// --- capture source inspection ---
// Folds one visible scene source into the best capture status found so far.
CaptureSourceStatus fold_capture_source(CaptureSourceStatus current, std::string_view source_id);

} // namespace playtape
