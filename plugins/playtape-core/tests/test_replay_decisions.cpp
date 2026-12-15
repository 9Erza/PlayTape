#include "test_replay_decisions.hpp"
#include "../core/replay_decisions.hpp"
#include "test_replay_controller.hpp"
#include "pt_check.hpp"

#include <iostream>

namespace playtape::tests {

namespace {

void test_state_predicates()
{
	PT_CHECK(is_active_or_starting(ReplayState::Buffering));
	PT_CHECK(is_active_or_starting(ReplayState::Starting));
	PT_CHECK(is_active_or_starting(ReplayState::ExternallyControlled));
	PT_CHECK(!is_active_or_starting(ReplayState::Saving));
	PT_CHECK(is_buffer_busy(ReplayState::Saving));
	PT_CHECK(is_buffer_busy(ReplayState::Stopping));
	PT_CHECK(!is_buffer_busy(ReplayState::Idle));
	PT_CHECK(!is_buffer_busy(ReplayState::Error));
	PT_CHECK(is_stopped_like(ReplayState::Stopping));
	PT_CHECK(!is_stopped_like(ReplayState::Error));
	PT_CHECK(can_apply_settings_now(ReplayState::Error));
	PT_CHECK(!can_apply_settings_now(ReplayState::Stopping));
	PT_CHECK(buffer_vanished(ReplayState::Buffering, false));
	PT_CHECK(!buffer_vanished(ReplayState::Buffering, true));
	PT_CHECK(!buffer_vanished(ReplayState::Saving, false));
	PT_CHECK(resting_state(true) == ReplayState::Idle);
	PT_CHECK(resting_state(false) == ReplayState::Disabled);
	PT_CHECK(state_after_save(ReplayOwnership::ExternalOrUser) == ReplayState::ExternallyControlled);
	PT_CHECK(state_after_save(ReplayOwnership::PlayTapeAuto) == ReplayState::Buffering);
	PT_CHECK(ownership_for_started_buffer(false, false) == ReplayOwnership::ExternalOrUser);
	PT_CHECK(ownership_for_started_buffer(true, true) == ReplayOwnership::PlayTapeManual);
	PT_CHECK(ownership_for_started_buffer(true, false) == ReplayOwnership::PlayTapeAuto);
}

void test_save_admission_rules()
{
	PT_CHECK(is_save_debounced(ReplaySaveOperationState::Saving, false));
	PT_CHECK(is_save_debounced(ReplaySaveOperationState::SaveRequested, false));
	PT_CHECK(is_save_debounced(ReplaySaveOperationState::Idle, true));
	PT_CHECK(!is_save_debounced(ReplaySaveOperationState::Failed, false));
	PT_CHECK(!is_save_debounced(ReplaySaveOperationState::Saved, false));

	PT_CHECK(buffer_allows_save(true, ReplayState::Idle)); // OBS says it runs
	PT_CHECK(buffer_allows_save(false, ReplayState::Buffering));
	PT_CHECK(buffer_allows_save(false, ReplayState::ExternallyControlled));
	PT_CHECK(!buffer_allows_save(false, ReplayState::Starting));
	PT_CHECK(!buffer_allows_save(false, ReplayState::Idle));

	PT_CHECK(disk_too_low(0.1));
	PT_CHECK(!disk_too_low(0.25));
	PT_CHECK(!disk_too_low(0.0));  // unknown free space never blocks a save
	PT_CHECK(!disk_too_low(-1.0));
}

void test_restart_rules()
{
	PT_CHECK(admit_restart(ReplayState::Idle, ReplayOwnership::None, false) == RestartAdmission::ApplyNow);
	PT_CHECK(admit_restart(ReplayState::Error, ReplayOwnership::None, true) == RestartAdmission::ApplyNow);
	PT_CHECK(admit_restart(ReplayState::Buffering, ReplayOwnership::ExternalOrUser, false) ==
		 RestartAdmission::RefusedExternal);
	PT_CHECK(admit_restart(ReplayState::Buffering, ReplayOwnership::PlayTapeAuto, true) ==
		 RestartAdmission::AlreadyPending);
	PT_CHECK(admit_restart(ReplayState::Buffering, ReplayOwnership::PlayTapeAuto, false) ==
		 RestartAdmission::StopFirst);

	PT_CHECK(restart_should_start(ReplayOwnership::PlayTapeManual, GameSessionState::NotRunning));
	PT_CHECK(restart_should_start(ReplayOwnership::PlayTapeAuto, GameSessionState::GameRunningForeground));
	PT_CHECK(restart_should_start(ReplayOwnership::PlayTapeAuto, GameSessionState::GameRunningBackground));
	PT_CHECK(!restart_should_start(ReplayOwnership::PlayTapeAuto, GameSessionState::GameExited));
	PT_CHECK(!restart_should_start(ReplayOwnership::None, GameSessionState::GameRunningForeground));
}

void test_game_exit_plan()
{
	GameExitInput in;
	in.state = ReplayState::Idle;
	PT_CHECK(!plan_game_exit(in).buffer_active); // nothing running: nothing to do
	in.state = ReplayState::Error;
	PT_CHECK(!plan_game_exit(in).buffer_active);

	in.state = ReplayState::Buffering;
	in.ownership = ReplayOwnership::PlayTapeAuto;
	in.grace_seconds = 0;
	GameExitPlan plan = plan_game_exit(in);
	PT_CHECK(plan.buffer_active && plan.stop == ExitStop::Immediate && !plan.save_first);
	in.grace_seconds = 15;
	PT_CHECK(plan_game_exit(in).stop == ExitStop::AfterGrace);

	in.auto_save_on_exit = true; // R-07
	PT_CHECK(plan_game_exit(in).save_first);
	in.state = ReplayState::Saving; // already saving: no second save, the stop is deferred by the controller
	PT_CHECK(!plan_game_exit(in).save_first && plan_game_exit(in).stop == ExitStop::AfterGrace);

	// A buffer the user started by hand is theirs: saved on exit if asked, but never stopped.
	in.state = ReplayState::Buffering;
	in.ownership = ReplayOwnership::PlayTapeManual;
	plan = plan_game_exit(in);
	PT_CHECK(plan.save_first && plan.stop == ExitStop::None);

	// External buffers are left alone and never saved automatically.
	in.ownership = ReplayOwnership::ExternalOrUser;
	plan = plan_game_exit(in);
	PT_CHECK(plan.buffer_active && !plan.save_first && plan.stop == ExitStop::None);

	// Starting: ownership is not known yet, the pending auto-start flag decides.
	in.state = ReplayState::Starting;
	in.ownership = ReplayOwnership::None;
	in.auto_start_pending = true;
	PT_CHECK(plan_game_exit(in).stop == ExitStop::AfterGrace);
	in.auto_start_pending = false;
	PT_CHECK(plan_game_exit(in).stop == ExitStop::None);
}

void test_capture_status_fold()
{
	using S = CaptureSourceStatus;
	S status = S::Missing;
	status = fold_capture_source(status, "color_source");
	PT_CHECK(status == S::ReadySynthetic);
	status = fold_capture_source(status, "monitor_capture"); // display beats synthetic
	PT_CHECK(status == S::ReadyDisplayCapture);
	status = fold_capture_source(status, "image_source");    // synthetic never downgrades
	PT_CHECK(status == S::ReadyDisplayCapture);
	status = fold_capture_source(status, "window_capture");
	PT_CHECK(status == S::ReadyWindowCapture);
	status = fold_capture_source(status, "monitor_capture"); // display never beats window
	PT_CHECK(status == S::ReadyWindowCapture);
	status = fold_capture_source(status, "game_capture");
	PT_CHECK(status == S::ReadyGameCapture);
	status = fold_capture_source(status, "window_capture");  // game capture is final
	PT_CHECK(status == S::ReadyGameCapture);
	PT_CHECK(fold_capture_source(S::Missing, "browser_source") == S::Missing);
}

} // namespace

void run_replay_decisions_tests()
{
	test_state_predicates();
	test_save_admission_rules();
	test_restart_rules();
	test_game_exit_plan();
	test_capture_status_fold();
	std::cout << "replay decisions: OK" << std::endl;
}

void run_replay_tests()
{
	run_replay_controller_tests();
	run_replay_decisions_tests();
}

} // namespace playtape::tests
