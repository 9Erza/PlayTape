#include "replay_decisions.hpp"

namespace playtape {

bool is_active_or_starting(ReplayState state)
{
	return state == ReplayState::Buffering || state == ReplayState::Starting ||
	       state == ReplayState::ExternallyControlled;
}

bool is_buffer_busy(ReplayState state)
{
	return is_active_or_starting(state) || state == ReplayState::Saving || state == ReplayState::Stopping;
}

bool is_stopped_like(ReplayState state)
{
	return state == ReplayState::Idle || state == ReplayState::Disabled || state == ReplayState::Stopping;
}

bool can_apply_settings_now(ReplayState state)
{
	return state == ReplayState::Idle || state == ReplayState::Disabled || state == ReplayState::Error;
}

bool buffer_vanished(ReplayState state, bool obs_buffer_active)
{
	if (obs_buffer_active) return false;
	return state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
}

ReplayState resting_state(bool auto_replay_enabled)
{
	return auto_replay_enabled ? ReplayState::Idle : ReplayState::Disabled;
}

ReplayState state_after_save(ReplayOwnership ownership)
{
	return ownership == ReplayOwnership::ExternalOrUser ? ReplayState::ExternallyControlled : ReplayState::Buffering;
}

ReplayOwnership ownership_for_started_buffer(bool playtape_start_pending, bool manual_start)
{
	if (!playtape_start_pending) return ReplayOwnership::ExternalOrUser;
	return manual_start ? ReplayOwnership::PlayTapeManual : ReplayOwnership::PlayTapeAuto;
}

bool is_save_debounced(ReplaySaveOperationState save_state, bool save_requested)
{
	if (save_requested) return true;
	return save_state == ReplaySaveOperationState::Saving || save_state == ReplaySaveOperationState::SaveRequested;
}

bool buffer_allows_save(bool obs_buffer_active, ReplayState state)
{
	if (obs_buffer_active) return true;
	return state == ReplayState::Buffering || state == ReplayState::ExternallyControlled;
}

bool disk_too_low(double free_gb)
{
	return free_gb > 0.0 && free_gb < kMinFreeDiskGb;
}

RestartAdmission admit_restart(ReplayState state, ReplayOwnership ownership, bool restart_pending)
{
	if (can_apply_settings_now(state)) return RestartAdmission::ApplyNow;
	if (ownership == ReplayOwnership::ExternalOrUser) return RestartAdmission::RefusedExternal;
	return restart_pending ? RestartAdmission::AlreadyPending : RestartAdmission::StopFirst;
}

bool restart_should_start(ReplayOwnership previous_owner, GameSessionState last_session)
{
	if (previous_owner == ReplayOwnership::PlayTapeManual) return true;
	if (previous_owner != ReplayOwnership::PlayTapeAuto) return false;
	return last_session == GameSessionState::GameRunningForeground ||
	       last_session == GameSessionState::GameRunningBackground;
}

namespace {

bool buffer_runs_for_exit(ReplayState state)
{
	return state == ReplayState::Buffering || state == ReplayState::Starting || state == ReplayState::Saving;
}

bool playtape_started(ReplayOwnership ownership)
{
	return ownership == ReplayOwnership::PlayTapeAuto || ownership == ReplayOwnership::PlayTapeManual;
}

// Ownership is only assigned on STARTED, so a buffer that is still starting counts through the
// pending automatic-start flag.
bool automatically_owned(const GameExitInput &input)
{
	if (input.ownership == ReplayOwnership::PlayTapeAuto) return true;
	return input.state == ReplayState::Starting && input.auto_start_pending;
}

CaptureSourceStatus fold_window_capture(CaptureSourceStatus current)
{
	return current == CaptureSourceStatus::ReadyGameCapture ? current : CaptureSourceStatus::ReadyWindowCapture;
}

CaptureSourceStatus fold_display_capture(CaptureSourceStatus current)
{
	const bool upgradable = current == CaptureSourceStatus::Missing || current == CaptureSourceStatus::ReadySynthetic;
	return upgradable ? CaptureSourceStatus::ReadyDisplayCapture : current;
}

CaptureSourceStatus fold_synthetic_source(CaptureSourceStatus current)
{
	return current == CaptureSourceStatus::Missing ? CaptureSourceStatus::ReadySynthetic : current;
}

} // namespace

GameExitPlan plan_game_exit(const GameExitInput &input)
{
	GameExitPlan plan;
	plan.buffer_active = buffer_runs_for_exit(input.state);
	if (!plan.buffer_active) {
		return plan;
	}
	// R-07: "save a clip when the game ends" for a buffer PlayTape owns.
	plan.save_first = input.auto_save_on_exit && playtape_started(input.ownership) &&
			  input.state == ReplayState::Buffering;
	if (automatically_owned(input)) { // an externally controlled buffer stays on
		plan.stop = input.grace_seconds > 0 ? ExitStop::AfterGrace : ExitStop::Immediate;
	}
	return plan;
}

CaptureSourceStatus fold_capture_source(CaptureSourceStatus current, std::string_view source_id)
{
	if (source_id == "game_capture") return CaptureSourceStatus::ReadyGameCapture;
	if (source_id == "window_capture") return fold_window_capture(current);
	if (source_id == "monitor_capture") return fold_display_capture(current);
	if (source_id == "color_source" || source_id == "image_source") return fold_synthetic_source(current);
	return current;
}

} // namespace playtape
