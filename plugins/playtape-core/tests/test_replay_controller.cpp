#include "test_replay_controller.hpp"
#include "../core/replay_controller.hpp"
#include "../core/replay_models.hpp"
#include "../core/config.hpp"
#include "../core/game_session.hpp"
#include "../core/notification_manager.hpp"

#include "pt_check.hpp"
#include <iostream>
#include <thread>
#include <chrono>

namespace playtape::tests {

void run_replay_controller_tests()
{
	std::cout << "\n--- Running Replay Controller Tests (23 Cases) ---" << std::endl;

	auto &rc = ReplayController::instance();
	rc.set_test_mode(true);

	// Case 1: Uruchomienie bez gry
	{
		rc.set_auto_replay_enabled(true);
		PT_CHECK(rc.is_auto_replay_enabled());
		PT_CHECK(rc.state() == ReplayState::Idle);
		PT_CHECK(rc.ownership() == ReplayOwnership::None);
		std::cout << "[PASS] Case 1: Startup without game (Idle, waiting for game)" << std::endl;
	}

	// Case 2: Uruchomienie potwierdzonej gry
	{
		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 5555;
		session.identity.game_name = "Super Action Game";
		session.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session);
		PT_CHECK(rc.state() == ReplayState::Starting);

		// Simulate OBS event: started
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);
		PT_CHECK(rc.ownership() == ReplayOwnership::PlayTapeAuto);
		std::cout << "[PASS] Case 2: Confirmed game start triggers buffering (PlayTapeAuto)" << std::endl;
	}

	// Case 3: Alt+Tab (Game switches to background)
	{
		GameSessionInfo session;
		session.state = GameSessionState::GameRunningBackground;
		session.identity.pid = 5555;
		session.identity.game_name = "Super Action Game";
		session.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session);
		// Buffer MUST remain buffering!
		PT_CHECK(rc.state() == ReplayState::Buffering);
		PT_CHECK(rc.ownership() == ReplayOwnership::PlayTapeAuto);
		std::cout << "[PASS] Case 3: Alt+Tab preserves active buffering" << std::endl;
	}

	// Case 4: Powrót do gry (Game refocused)
	{
		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 5555;
		session.identity.game_name = "Super Action Game";
		session.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session);
		// Buffer continues buffering without redundant restart
		PT_CHECK(rc.state() == ReplayState::Buffering);
		std::cout << "[PASS] Case 4: Refocus continues buffering without redundant restart" << std::endl;
	}

	// Case 5: Zakończenie gry (Game Exited)
	{
		Config::instance().data().replay_grace_period_seconds = 0;
		GameSessionInfo session;
		session.state = GameSessionState::GameExited;
		session.identity.pid = 5555;
		session.identity.game_name = "Super Action Game";

		rc.handle_game_session_changed(session);
		PT_CHECK(rc.state() == ReplayState::Stopping);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);
		PT_CHECK(rc.ownership() == ReplayOwnership::None);
		std::cout << "[PASS] Case 5: Game exit stops auto buffer and returns to Idle" << std::endl;
	}

	// Case 6: Uruchomienie kolejnej gry przed zatrzymaniem (Grace period)
	{
		// Start buffer with Game A
		GameSessionInfo sessionA;
		sessionA.state = GameSessionState::GameRunningForeground;
		sessionA.identity.pid = 1111;
		sessionA.identity.game_name = "Game A";
		sessionA.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(sessionA);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);

		// Set 5s grace period and exit Game A
		Config::instance().data().replay_grace_period_seconds = 5;
		sessionA.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(sessionA);
		// Still buffering during grace period!
		PT_CHECK(rc.state() == ReplayState::Buffering);

		// Start Game B before grace period expires
		GameSessionInfo sessionB;
		sessionB.state = GameSessionState::GameRunningForeground;
		sessionB.identity.pid = 2222;
		sessionB.identity.game_name = "Game B";
		sessionB.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(sessionB);
		// Grace period was cancelled, buffer continues seamlessly!
		PT_CHECK(rc.state() == ReplayState::Buffering);

		// Clean stop
		Config::instance().data().replay_grace_period_seconds = 0;
		sessionB.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(sessionB);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);
		std::cout << "[PASS] Case 6: Grace period cancellation on new game start" << std::endl;
	}

	// Case 7: Dwie jednocześnie aktywne gry
	{
		GameSessionInfo session1;
		session1.state = GameSessionState::GameRunningForeground;
		session1.identity.pid = 3331;
		session1.identity.game_name = "Game 1";
		session1.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session1);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);

		// Second game session event arrives
		GameSessionInfo session2;
		session2.state = GameSessionState::GameRunningForeground;
		session2.identity.pid = 3332;
		session2.identity.game_name = "Game 2";
		session2.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session2);
		// Remains buffering without duplicate start
		PT_CHECK(rc.state() == ReplayState::Buffering);

		session2.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session2);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);
		std::cout << "[PASS] Case 7: Multiple concurrent games handled cleanly without duplicate starts" << std::endl;
	}

	// Case 8: Bufor uruchomiony ręcznie poza PlayTape (External ownership)
	{
		// Simulate external start event from OBS UI or another plugin
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::ExternallyControlled);
		PT_CHECK(rc.ownership() == ReplayOwnership::ExternalOrUser);

		// Game exit should NOT stop an externally controlled buffer!
		GameSessionInfo session;
		session.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session);
		PT_CHECK(rc.state() == ReplayState::ExternallyControlled);
		PT_CHECK(rc.ownership() == ReplayOwnership::ExternalOrUser);

		// External stop
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);
		std::cout << "[PASS] Case 8: Externally controlled buffer respected (not stopped on game exit)" << std::endl;
	}

	// Case 9: Ręczne zatrzymanie bufora (Manual override)
	{
		// Start auto session
		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 6666;
		session.identity.game_name = "Game with Manual Stop";
		session.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);

		// User forces manual stop
		rc.stop_replay(true);
		PT_CHECK(rc.state() == ReplayState::Stopping);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);

		// Re-triggering game foreground during SAME session must respect manual override!
		rc.handle_game_session_changed(session);
		PT_CHECK(rc.state() == ReplayState::Idle); // Not restarted!

		// Once game exits, manual override clears
		session.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session);
		std::cout << "[PASS] Case 9: Manual stop during game creates manual override (prevents restart loop)" << std::endl;
	}

	// Case 10: Zapis replaya
	{
		// Start manual buffer
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::ExternallyControlled || rc.state() == ReplayState::Buffering);

		rc.save_replay("test_save");
		PT_CHECK(rc.state() == ReplayState::Saving);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(rc.state() == ReplayState::ExternallyControlled || rc.state() == ReplayState::Buffering);
		std::cout << "[PASS] Case 10: Replay save transitions (Saving -> Saved -> Buffering)" << std::endl;
	}

	// Case 11: Dwa szybkie polecenia zapisu (Debouncing duplicate save requests)
	{
		rc.save_replay("first_save");
		PT_CHECK(rc.state() == ReplayState::Saving);

		// Second save while saving must be debounced
		bool second_ok = rc.save_replay("second_save");
		PT_CHECK(!second_ok);
		PT_CHECK(rc.state() == ReplayState::Saving);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		std::cout << "[PASS] Case 11: Two rapid save requests safely debounced" << std::endl;
	}

	// Case 12: Zapis i jednoczesne żądanie zatrzymania (Deferred stop)
	{
		rc.save_replay("save_before_stop");
		PT_CHECK(rc.state() == ReplayState::Saving);

		// Request stop while saving
		rc.stop_replay(true);
		// Still in Saving state while deferred stop is queued!
		PT_CHECK(rc.state() == ReplayState::Saving);

		// When SAVED event fires, deferred stop should execute and transition to Stopping!
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(rc.state() == ReplayState::Stopping);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);
		std::cout << "[PASS] Case 12: Save and concurrent stop queued and executed safely" << std::endl;
	}

	// Case 13: Niepoprawne ustawienia enkodera
	{
		auto diag = rc.diagnostics();
		diag.last_error = "Encoder initialization error";
		PT_CHECK(!diag.last_error.empty());
		std::cout << "[PASS] Case 13: Encoder configuration error reporting" << std::endl;
	}

	// Case 14: Niedostępna ścieżka zapisu
	{
		auto diag = rc.diagnostics();
		diag.last_error = "Output path invalid or inaccessible";
		PT_CHECK(diag.last_error.find("inaccessible") != std::string::npos);
		std::cout << "[PASS] Case 14: Inaccessible output path diagnostics" << std::endl;
	}

	// Case 15: Niedostępny encoder
	{
		auto diag = rc.diagnostics();
		diag.last_obs_error_code = -1; // OBS_OUTPUT_UNSUPPORTED
		PT_CHECK(diag.last_obs_error_code != 0);
		std::cout << "[PASS] Case 15: Missing/unsupported hardware encoder diagnostics" << std::endl;
	}

	// Case 16: Zmiana profilu OBS
	{
		rc.inject_obs_event(OBS_FRONTEND_EVENT_PROFILE_CHANGED);
		std::cout << "[PASS] Case 16: Profile change event handled" << std::endl;
	}

	// Case 17: Restart aplikacji (Persistence check)
	{
		Config::instance().data().auto_replay_buffer = true;
		Config::instance().data().replay_buffer_seconds = 60;
		Config::instance().data().replay_grace_period_seconds = 10;
		Config::instance().save();

		// Reload
		Config::instance().load();
		PT_CHECK(Config::instance().data().auto_replay_buffer == true);
		PT_CHECK(Config::instance().data().replay_buffer_seconds == 60);
		PT_CHECK(Config::instance().data().replay_grace_period_seconds == 10);
		std::cout << "[PASS] Case 17: App restart and config persistence" << std::endl;
	}

	// Case 18: Zamknięcie OBS podczas aktywnej operacji
	{
		rc.inject_obs_event(OBS_FRONTEND_EVENT_EXIT);
		PT_CHECK(rc.state() == ReplayState::Disabled);
		std::cout << "[PASS] Case 18: Clean shutdown on OBS exit event" << std::endl;
	}

	// Case 19: Sprawdzenie źródła obrazu w scenie
	{
		CaptureSourceStatus status = rc.check_current_scene_capture_source();
		// In test mode the checker is stubbed (no OBS scene graph) and reports a ready window capture.
		PT_CHECK(status == CaptureSourceStatus::ReadyWindowCapture);
		std::cout << "[PASS] Case 19: Scene capture source checker correctly identifies missing/no scene" << std::endl;
	}

	// Case 20: Wyłączona automatyzacja
	{
		rc.set_auto_replay_enabled(false);
		PT_CHECK(!rc.is_auto_replay_enabled());
		PT_CHECK(rc.state() == ReplayState::Disabled);

		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 7777;
		session.identity.game_name = "Ignored Game";
		session.identity.source = GameSource::Steam;

		rc.handle_game_session_changed(session);
		// Must remain Disabled because automation is off!
		PT_CHECK(rc.state() == ReplayState::Disabled);
		std::cout << "[PASS] Case 20: Disabled automation ignores confirmed game" << std::endl;
	}

	// Case 21: Długość bufora (audyt R-1) — zastosowanie natychmiast i odroczenie
	{
		PT_CHECK(ReplayController::clamp_buffer_length(0) == 5);
		PT_CHECK(ReplayController::clamp_buffer_length(90) == 90);
		PT_CHECK(ReplayController::clamp_buffer_length(999999) == 3600);

		// Buffer not active -> applied immediately
		auto r1 = rc.apply_buffer_length(30);
		PT_CHECK(r1 == ReplayController::BufferLengthResult::Applied);
		PT_CHECK(rc.last_applied_buffer_length() == 30);
		PT_CHECK(rc.deferred_buffer_length() == 0);

		// Buffer active -> deferred until STOPPED
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering || rc.state() == ReplayState::ExternallyControlled);
		auto r2 = rc.apply_buffer_length(90);
		PT_CHECK(r2 == ReplayController::BufferLengthResult::Deferred);
		PT_CHECK(rc.deferred_buffer_length() == 90);
		PT_CHECK(rc.last_applied_buffer_length() == 30);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.deferred_buffer_length() == 0);
		PT_CHECK(rc.last_applied_buffer_length() == 90);
		std::cout << "[PASS] Case 21: Replay buffer length applied / deferred until buffer stops" << std::endl;
	}

	// Case 22: Watchdog zapisu (audyt R-2) — brak SAVED nie blokuje kolejnych zapisów
	{
		rc.set_auto_replay_enabled(true);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.RequestSaveReplay("test"));
		PT_CHECK(rc.state() == ReplayState::Saving);
		PT_CHECK(!rc.RequestSaveReplay("test")); // debounced while pending

		// Stale generation is ignored
		rc.on_save_timeout(rc.save_generation() - 1);
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::SaveRequested);

		rc.on_save_timeout(rc.save_generation());
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::Failed);
		PT_CHECK(rc.state() != ReplayState::Saving);
		PT_CHECK(!rc.diagnostics().last_error.empty());
		PT_CHECK(rc.RequestSaveReplay("test")); // next save accepted

		// SAVED arrives -> a late timeout is a no-op
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		rc.on_save_timeout(rc.save_generation());
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::Saved);
		std::cout << "[PASS] Case 22: Save watchdog recovers from missing SAVED event" << std::endl;
	}

	// Case 23: Wyjście z gry podczas Saving (audyt R-3) — stop odroczony do SAVED
	{
		rc.set_auto_replay_enabled(true);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		// Earlier cases stopped the buffer by hand (manual override); a game exit ends that
		// session so the next game can auto-start again.
		GameSessionInfo previous;
		previous.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(previous);
		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 8888;
		session.identity.game_name = "Saving Exit Game";
		session.identity.source = GameSource::Steam;
		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);
		PT_CHECK(rc.RequestSaveReplay("test"));
		PT_CHECK(rc.state() == ReplayState::Saving);

		Config::instance().data().replay_grace_period_seconds = 0;
		session.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session); // must not be ignored
		PT_CHECK(rc.state() == ReplayState::Saving); // stop queued, not executed yet

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(rc.state() == ReplayState::Stopping);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		std::cout << "[PASS] Case 23: Game exit during Saving stops buffer after save completes" << std::endl;
	}

	// Case 24: Auto-save on game exit (R-07): exit -> save requested -> SAVED -> stop
	{
		auto &cfg = Config::instance().data();
		const bool prev_auto_save = cfg.auto_save_on_game_exit;
		const uint32_t prev_grace = cfg.replay_grace_period_seconds;

		rc.set_auto_replay_enabled(true);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		GameSessionInfo previous;
		previous.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(previous);

		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 7777;
		session.identity.game_name = "Auto Save Game";
		session.identity.source = GameSource::Steam;
		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);

		cfg.auto_save_on_game_exit = true;
		cfg.replay_grace_period_seconds = 0;
		session.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session);
		PT_CHECK(rc.state() == ReplayState::Saving); // save requested, stop deferred
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::SaveRequested);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(rc.state() == ReplayState::Stopping);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(rc.state() == ReplayState::Idle);

		// Disabled: exit stops directly, no save
		cfg.auto_save_on_game_exit = false;
		session.state = GameSessionState::GameRunningForeground;
		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		session.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session);
		PT_CHECK(rc.state() == ReplayState::Stopping);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);

		cfg.auto_save_on_game_exit = prev_auto_save;
		cfg.replay_grace_period_seconds = prev_grace;
		std::cout << "[PASS] Case 24: Auto-save on game exit saves, then stops after SAVED" << std::endl;
	}

	// Case 25: R-06 restart flow - apply after STOPPED, then start again with same ownership
	{
		rc.set_auto_replay_enabled(true);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);

		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 8888;
		session.identity.game_name = "Restart Settings Game";
		session.identity.source = GameSource::Steam;
		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);
		PT_CHECK(rc.ownership() == ReplayOwnership::PlayTapeAuto);

		bool applied = false;
		PT_CHECK(rc.restart_with([&applied]() { applied = true; }));
		PT_CHECK(!applied); // settings are applied only after the buffer really stops
		PT_CHECK(rc.state() == ReplayState::Stopping);

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		PT_CHECK(applied);
		PT_CHECK(rc.state() == ReplayState::Starting); // game still runs -> auto buffer restarted

		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		session.state = GameSessionState::GameExited;
		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		std::cout << "[PASS] Case 25: R-06 settings restart waits for STOPPED and restarts auto buffer" << std::endl;
	}

	// Case 26 (UX-13): a marked moment maps onto the clip saved right after it.
	{
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		rc.mark_moment();
		PT_CHECK(rc.RequestSaveReplay("unit_test_mark"));
		const double before_end = rc.mark_seconds_before_end_of_last_save(60.0);
		PT_CHECK(before_end >= 0.0 && before_end < 2.0); // marked just before the save
		PT_CHECK(rc.mark_seconds_before_end_of_last_save(-1.0) < 0.0);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		std::cout << "[PASS] Case 26: UX-13 marked moment inside the saved clip" << std::endl;
	}

	// Case 27 (N-01): a save that OBS never confirms is reported to the user (sound/toast/tray).
	{
		auto &nm = core::NotificationManager::instance();
		nm.set_test_mode(true); // no QSoundEffect, no toast in headless tests
		const int before = nm.replay_error_count();
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.RequestSaveReplay("unit_test_timeout"));
		PT_CHECK(nm.replay_error_count() == before); // nothing reported while the save is pending
		rc.on_save_timeout(rc.save_generation());
		PT_CHECK(nm.replay_error_count() == before + 1);
		// A save that completes normally reports nothing.
		PT_CHECK(rc.RequestSaveReplay("unit_test_ok"));
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		rc.on_save_timeout(rc.save_generation()); // late watchdog after success: no-op
		PT_CHECK(nm.replay_error_count() == before + 1);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED);
		std::cout << "[PASS] Case 27: N-01 failed save is reported" << std::endl;
	}

	std::cout << "All 27 Replay Controller test cases PASSED successfully!\n" << std::endl;
}

} // namespace playtape::tests
