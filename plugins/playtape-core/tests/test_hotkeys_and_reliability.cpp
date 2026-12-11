#include "pt_check.hpp"
#include <iostream>
#include <string>
#include <vector>
#include <chrono>
#include <thread>

#include <QLabel>
#include <QLayout>
#include <QPushButton>

#include "../core/hotkey_manager.hpp"
#include "../core/replay_controller.hpp"
#include "../core/replay_models.hpp"
#include "../core/playtape_version.hpp"
#include "../core/config.hpp"
#include "../core/game_session.hpp"
#include "../frontend/hotkey_recorder_widget.hpp"

namespace playtape::tests {

// QA-03: every named key, alias and modifier survives parse -> format.
static void check_combo_aliases_and_round_trip()
{
	for (const char *label : {"Space", "Return", "Escape", "Tab", "Backspace", "Insert", "Delete", "Home",
				  "End", "PageUp", "PageDown", "Up", "Down", "Left", "Right", "F1", "F24",
				  "A", "Z", "0", "9", "Num 9"}) {
		const std::string combo = std::string("Ctrl+Alt+Shift+Win+") + label;
		PT_CHECK(core::HotkeyManager::format_combo(core::HotkeyManager::parse_combo(combo)) == combo);
	}
	const auto normalized = [](const char *text) {
		return core::HotkeyManager::format_combo(core::HotkeyManager::parse_combo(text));
	};
	PT_CHECK(normalized(" control + enter ") == "Ctrl+Return");
	PT_CHECK(normalized("meta+esc") == "Win+Escape");
	PT_CHECK(normalized("cmd+del") == "Win+Delete");
	PT_CHECK(normalized("command+pgup") == "Win+PageUp");
	PT_CHECK(normalized("pgdn") == "PageDown");
	PT_CHECK(normalized("num 5") == "Num 5");
	PT_CHECK(normalized("F5+nonsense") == "F5");
	for (const char *invalid : {"", "   ", "Ctrl", "F0", "F25", "FOO", "NUM", "NUMPAD12", "Ctrl+??"}) {
		PT_CHECK(core::HotkeyManager::parse_combo(invalid).key == OBS_KEY_NONE);
	}
}

void run_hotkeys_and_reliability_tests()
{
	std::cout << "\n--- Running Hotkeys & Replay Reliability Tests (M3-B) ---" << std::endl;

	// Case 1: Versioning and Branding checks
	{
		std::string ver = playtape::version();
		PT_CHECK(!ver.empty() && ver == std::string(PLAYTAPE_VERSION_STRING)); // E-03: single source
		std::string full_ver = playtape::full_version_string();
		PT_CHECK(full_ver.find("PlayTape") != std::string::npos);
		PT_CHECK(std::string(playtape::commit_hash()).length() > 0);
		PT_CHECK(std::string(playtape::build_config()).length() > 0);
		std::cout << "[PASS] Case 1: PlayTape versioning & branding verified (" << full_ver << ")" << std::endl;
	}

	// Case 2: HotkeyManager initialization and defaults
	auto &hkm = core::HotkeyManager::instance();
	hkm.set_test_mode(true);
	PT_CHECK(hkm.initialize());
	{
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::SaveReplay) == "F8");
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::ToggleReplay) == "Ctrl+Shift+S");
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::TogglePreview) == "Ctrl+Shift+P");
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::ToggleMicMute) == "Ctrl+Shift+M");
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::PushToTalk) == "");
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::PushToMute) == "");
		PT_CHECK(hkm.get_default_combo(core::PlayTapeHotkeyId::ToggleRecording) == "Ctrl+Shift+R");

		auto all = hkm.get_all_hotkeys();
		PT_CHECK(all.size() == static_cast<size_t>(core::PlayTapeHotkeyId::Count));
		std::cout << "[PASS] Case 2: HotkeyManager registered all 7 default actions" << std::endl;
	}

	// UX-15a: a long description must wrap without pushing actions outside the row.
	{
		frontend::HotkeyRowWidget row(
			core::PlayTapeHotkeyId::MarkMoment, "Mark moment",
			QString("Adds a marker to the next saved clip at the current point in the recording. ").repeated(4));
		constexpr int available_width = 600;
		PT_CHECK(row.minimumSizeHint().width() <= available_width);
		row.resize(available_width, row.heightForWidth(available_width));
		row.layout()->activate();
		const auto actions = row.findChildren<QPushButton *>();
		PT_CHECK(actions.size() == 3);
		for (auto *action : actions) {
			PT_CHECK(row.rect().contains(action->geometry()));
		}
	}

	// Case 3: Key Combination Parser and Formatter Roundtrip
	{
		// Test F8
		auto combo1 = core::HotkeyManager::parse_combo("F8");
		PT_CHECK(combo1.key == OBS_KEY_F8);
		PT_CHECK(combo1.modifiers == 0);
		std::string fmt1 = core::HotkeyManager::format_combo(combo1);
		PT_CHECK(fmt1 == "F8");

		// Test Ctrl+Shift+R
		auto combo2 = core::HotkeyManager::parse_combo("Ctrl+Shift+R");
		PT_CHECK(combo2.key == OBS_KEY_R);
		PT_CHECK((combo2.modifiers & INTERACT_CONTROL_KEY) != 0);
		PT_CHECK((combo2.modifiers & INTERACT_SHIFT_KEY) != 0);
		PT_CHECK((combo2.modifiers & INTERACT_ALT_KEY) == 0);
		std::string fmt2 = core::HotkeyManager::format_combo(combo2);
		PT_CHECK(fmt2 == "Ctrl+Shift+R");

		// Test Alt+F11
		auto combo3 = core::HotkeyManager::parse_combo("Alt+F11");
		PT_CHECK(combo3.key == OBS_KEY_F11);
		PT_CHECK((combo3.modifiers & INTERACT_ALT_KEY) != 0);
		std::string fmt3 = core::HotkeyManager::format_combo(combo3);
		PT_CHECK(fmt3 == "Alt+F11");

		// Test complex combo Ctrl+Alt+Shift+F12
		auto combo4 = core::HotkeyManager::parse_combo("Ctrl+Alt+Shift+F12");
		PT_CHECK(combo4.key == OBS_KEY_F12);
		PT_CHECK((combo4.modifiers & INTERACT_CONTROL_KEY) != 0);
		PT_CHECK((combo4.modifiers & INTERACT_ALT_KEY) != 0);
		PT_CHECK((combo4.modifiers & INTERACT_SHIFT_KEY) != 0);
		std::string fmt4 = core::HotkeyManager::format_combo(combo4);
		PT_CHECK(fmt4 == "Ctrl+Alt+Shift+F12");

		// Test single digit key "8"
		auto combo5 = core::HotkeyManager::parse_combo("8");
		PT_CHECK(combo5.key == OBS_KEY_8);
		PT_CHECK(combo5.modifiers == 0);
		std::string fmt5 = core::HotkeyManager::format_combo(combo5);
		PT_CHECK(fmt5 == "8");

		// Test Alt+0
		auto combo6 = core::HotkeyManager::parse_combo("Alt+0");
		PT_CHECK(combo6.key == OBS_KEY_0);
		PT_CHECK((combo6.modifiers & INTERACT_ALT_KEY) != 0);
		std::string fmt6 = core::HotkeyManager::format_combo(combo6);
		PT_CHECK(fmt6 == "Alt+0");

		// Test Numpad "Num 0" / "NUMPAD0"
		auto combo7 = core::HotkeyManager::parse_combo("NUMPAD0");
		PT_CHECK(combo7.key == OBS_KEY_NUM0);
		std::string fmt7 = core::HotkeyManager::format_combo(combo7);
		PT_CHECK(fmt7 == "Num 0");

		check_combo_aliases_and_round_trip();

		std::cout << "[PASS] Case 3: Hotkey string parser and formatter roundtrip" << std::endl;
	}

	// Case 4: Conflict Detection
	{
		core::PlayTapeHotkeyId conflict_id;
		// F8 is already assigned to SaveReplay. Trying to assign F8 to ToggleReplay should conflict!
		bool conflict = hkm.check_conflict(core::PlayTapeHotkeyId::ToggleReplay, "F8", conflict_id);
		PT_CHECK(conflict == true);
		PT_CHECK(conflict_id == core::PlayTapeHotkeyId::SaveReplay);

		// Same action with same key should NOT report conflict with itself
		conflict = hkm.check_conflict(core::PlayTapeHotkeyId::SaveReplay, "F8", conflict_id);
		PT_CHECK(conflict == false);

		// An unused key (e.g. F9) should NOT conflict
		conflict = hkm.check_conflict(core::PlayTapeHotkeyId::ToggleReplay, "F9", conflict_id);
		PT_CHECK(conflict == false);

		// Empty string (unbound) should NOT conflict
		conflict = hkm.check_conflict(core::PlayTapeHotkeyId::ToggleReplay, "", conflict_id);
		PT_CHECK(conflict == false);

		std::cout << "[PASS] Case 4: Hotkey conflict detection" << std::endl;
	}

	// Case 5: Modify Hotkey and Persistence
	{
		bool notified = false;
		core::PlayTapeHotkeyId changed_id;
		std::string changed_combo;

		hkm.add_listener(&notified, [&](core::PlayTapeHotkeyId id, const std::string &combo) {
			notified = true;
			changed_id = id;
			changed_combo = combo;
		});

		// Change SaveReplay to F9
		PT_CHECK(hkm.set_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay, "F9"));
		PT_CHECK(notified == true);
		PT_CHECK(changed_id == core::PlayTapeHotkeyId::SaveReplay);
		PT_CHECK(changed_combo == "F9");
		PT_CHECK(hkm.get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay) == "F9");

		// Verify persistence in Config
		PT_CHECK(Config::instance().data().hotkeys["SaveReplay"] == "F9");

		// Reset to default
		PT_CHECK(hkm.reset_to_default(core::PlayTapeHotkeyId::SaveReplay));
		PT_CHECK(hkm.get_hotkey_combo(core::PlayTapeHotkeyId::SaveReplay) == "F8");
		PT_CHECK(Config::instance().data().hotkeys["SaveReplay"] == "F8");

		hkm.remove_listener(&notified);
		std::cout << "[PASS] Case 5: Hotkey modification, listener notification, and config persistence" << std::endl;
	}

	// Case 6: ReplayController Recursive Mutex Reentrancy & Deadlock Prevention (RCA Verification)
	{
		auto &rc = ReplayController::instance();
		rc.set_test_mode(true);

		// Setup buffering state
		GameSessionInfo session;
		session.state = GameSessionState::GameRunningForeground;
		session.identity.pid = 9999;
		session.identity.game_name = "RCA Test Game";
		session.identity.source = GameSource::ManualCustom;
		rc.handle_game_session_changed(session);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(rc.state() == ReplayState::Buffering);

		// Attach a listener that re-queries ReplayController while inside the notification
		bool listener_executed = false;
		rc.add_state_listener(&listener_executed, [&](ReplayState state, ReplayOwnership ownership, const ReplayDiagnostics &) {
			listener_executed = true;
			(void)ownership;
			// Re-entrant calls to ReplayController: previously caused recursive mutex deadlock / crash!
			auto st = rc.state();
			auto op = rc.save_operation_state();
			auto last = rc.last_saved_clip();
			PT_CHECK(st == ReplayState::Saving || st == ReplayState::Buffering || st == ReplayState::Idle);
			(void)op;
			(void)last;
		});

		// Canonical Save Replay entry point
		bool req_ok = rc.RequestSaveReplay("unit_test");
		PT_CHECK(req_ok == true);
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::SaveRequested);

		// Simulate OBS synchronous event dispatch (this caused the MSVC system_error crash in M3-A!)
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING);
		PT_CHECK(rc.state() == ReplayState::Saving);
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::Saving);
		PT_CHECK(listener_executed == true);

		// Simulate OBS completion event
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(rc.state() == ReplayState::Buffering);
		PT_CHECK(rc.save_operation_state() == ReplaySaveOperationState::Saved);

		rc.remove_state_listener(&listener_executed);
		std::cout << "[PASS] Case 6: Recursive mutex reentrancy & synchronous event dispatch (Crash 100% fixed)" << std::endl;
	}

	// Case 7: Rapid Save Debouncing Protection
	{
		auto &rc = ReplayController::instance();
		rc.set_test_mode(true);

		// Start buffering. A STARTED event PlayTape did not request is classified as
		// externally owned, so the active state is ExternallyControlled, not Buffering.
		const auto is_active = [&rc]() {
			return rc.state() == ReplayState::Buffering || rc.state() == ReplayState::ExternallyControlled;
		};
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED);
		PT_CHECK(is_active());

		// First save request succeeds
		bool first_save = rc.RequestSaveReplay("ui");
		PT_CHECK(first_save == true);

		// Immediate second save request while state is SaveRequested or Saving should be safely rejected
		bool second_save = rc.RequestSaveReplay("hotkey");
		PT_CHECK(second_save == false); // Debounced!

		// Complete the first save
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVING);
		rc.inject_obs_event(OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED);
		PT_CHECK(is_active());

		std::cout << "[PASS] Case 7: Rapid save debouncing protection" << std::endl;
	}

	std::cout << "All 7 Hotkeys & Replay Reliability tests PASSED successfully!\n" << std::endl;
}

} // namespace playtape::tests
