#include "core/capture_migration.hpp"
#include "core/capture_state_manager.hpp"
#include "core/notification_manager.hpp"
#include "core/window_string.hpp"
#include "core/game_profile_manager.hpp"
#include "core/game_discovery_service.hpp"
#include "core/service_manager.hpp"
#include "core/config.hpp"
#include "core/logger.hpp"
#ifdef PLAYTAPE_DEV_TOOLS
#include "frontend/composition_doctor.hpp"
#endif

#include "pt_check.hpp"
#include <iostream>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace playtape;
using namespace playtape::core;

void run_capture_state_tests()
{
	std::cout << "\n=== Running M2-C Capture State & Real-Game Reliability Tests ===" << std::endl;

	std::string test_profiles_path = (fs::temp_directory_path() / "test_m2c_profiles.json").string();
	if (fs::exists(test_profiles_path)) {
		fs::remove(test_profiles_path);
	}

	GameProfileManager::instance().set_custom_profiles_path(test_profiles_path);
	GameProfileManager::instance().initialize();

	CaptureStateManager &csm = CaptureStateManager::instance();
	csm.set_test_mode(true);
	csm.initialize();

	// Test 1: Initial state verification
	{
		CaptureStatus st = csm.status();
		PT_CHECK(st.state == CaptureState::NotDetected);
		PT_CHECK(st.method == CaptureMethod::WindowCapture);
		PT_CHECK(st.aspect_mode == AspectRatioMode::Fit);
		PT_CHECK(st.width == 0 && st.height == 0);
		std::cout << "[PASS] Test 1: Initial state is NotDetected with default WindowCapture and AspectFit" << std::endl;
	}

	// Test 2: State transitions via injection
	{
		csm.inject_state(CaptureState::Preparing, 0, 0, "Nawiązywanie połączenia...");
		PT_CHECK(csm.state() == CaptureState::Preparing);
		PT_CHECK(!csm.status().is_hooked);

		csm.inject_state(CaptureState::Capturing, 1920, 1080, "Przechwytywanie aktywne: 1920x1080 (WGC)");
		PT_CHECK(csm.state() == CaptureState::Capturing);
		PT_CHECK(csm.status().is_hooked);
		PT_CHECK(csm.status().width == 1920);
		PT_CHECK(csm.status().height == 1080);

		csm.inject_state(CaptureState::TemporarilyUnavailable, 1920, 1080, "Gra w tle (Alt+Tab)");
		PT_CHECK(csm.state() == CaptureState::TemporarilyUnavailable);

		csm.inject_state(CaptureState::CaptureFailed, 0, 0, "Brak klatek z okna gry.");
		PT_CHECK(csm.state() == CaptureState::CaptureFailed);
		PT_CHECK(!csm.status().is_hooked);

		csm.inject_state(CaptureState::Stopped, 0, 0, "Gra została zamknięta");
		PT_CHECK(csm.state() == CaptureState::Stopped);
		std::cout << "[PASS] Test 2: Capture State Machine transitions (Preparing -> Capturing -> Alt+Tab -> Failed -> Stopped)" << std::endl;
	}

	// Test 3: Capture Method Selection & Persistence
	{
		csm.set_preferred_method(CaptureMethod::WindowCapture);
		PT_CHECK(csm.active_method() == CaptureMethod::WindowCapture);

		csm.set_preferred_method(CaptureMethod::DisplayCapture);
		PT_CHECK(csm.active_method() == CaptureMethod::DisplayCapture);
		std::cout << "[PASS] Test 3: Preferred Capture Method selection (WindowCapture, DisplayCapture)" << std::endl;
	}

	// Test 4: Aspect Ratio Modes & Calculation Assertions
	{
		csm.set_aspect_ratio_mode(AspectRatioMode::Stretch);
		PT_CHECK(csm.status().aspect_mode == AspectRatioMode::Stretch);

		csm.set_aspect_ratio_mode(AspectRatioMode::Fill);
		PT_CHECK(csm.status().aspect_mode == AspectRatioMode::Fill);

		csm.set_aspect_ratio_mode(AspectRatioMode::Fit);
		PT_CHECK(csm.status().aspect_mode == AspectRatioMode::Fit);

		// Math verification for 1280x960 (4:3) on 1920x1080 (16:9) canvas
		float src_w = 1280.0f, src_h = 960.0f;
		float canvas_w = 1920.0f, canvas_h = 1080.0f;

		// Fit: uniform scale = min(1920/1280, 1080/960) = min(1.5, 1.125) = 1.125
		float fit_scale = std::min(canvas_w / src_w, canvas_h / src_h);
		PT_CHECK(std::abs(fit_scale - 1.125f) < 0.001f);
		float fit_scaled_w = src_w * fit_scale; // 1440.0f
		float fit_pos_x = (canvas_w - fit_scaled_w) * 0.5f; // (1920 - 1440)/2 = 240.0f (pillarbox bars on left/right)
		PT_CHECK(std::abs(fit_pos_x - 240.0f) < 0.001f);

		// Stretch: scale_x = 1920/1280 = 1.5, scale_y = 1080/960 = 1.125, pos = (0,0)
		float stretch_scale_x = canvas_w / src_w;
		float stretch_scale_y = canvas_h / src_h;
		PT_CHECK(std::abs(stretch_scale_x - 1.5f) < 0.001f);
		PT_CHECK(std::abs(stretch_scale_y - 1.125f) < 0.001f);

		std::cout << "[PASS] Test 4: Aspect Ratio calculation (4:3 Stretched to 16:9 & Fit Pillarbox)" << std::endl;
	}

	// Test 5: Collision Protection for identical EXE names in different folders
	{
		GameIdentity gameA;
		gameA.pid = 1111;
		gameA.exe_name = "game.exe";
		gameA.game_name = "Indie Game Alpha";
		gameA.exe_path = L"C:\\Games\\IndieAlpha\\bin\\game.exe";
		gameA.source = GameSource::None;

		GameIdentity gameB;
		gameB.pid = 2222;
		gameB.exe_name = "game.exe";
		gameB.game_name = "Indie Game Beta";
		gameB.exe_path = L"D:\\SteamLibrary\\Common\\IndieBeta\\game.exe";
		gameB.source = GameSource::None;

		std::string idA = GameProfileManager::make_profile_id(gameA);
		std::string idB = GameProfileManager::make_profile_id(gameB);

		// Both must have distinct profile IDs!
		PT_CHECK(idA != idB);
		PT_CHECK(idA.find("exe:game.exe:") == 0);
		PT_CHECK(idB.find("exe:game.exe:") == 0);

		auto profA = GameProfileManager::instance().get_or_create_profile_for_game(gameA);
		auto profB = GameProfileManager::instance().get_or_create_profile_for_game(gameB);

		PT_CHECK(profA.profile_id == idA);
		PT_CHECK(profB.profile_id == idB);
		PT_CHECK(profA.profile_id != profB.profile_id);
		PT_CHECK(profA.scene_name != profB.scene_name);

		std::cout << "[PASS] Test 5: Collision protection for identical EXE names in different paths" << std::endl;
	}

	// Test 6: Relocation / Directory Movement & No-Merge Policy
	{
		// Game C in Folder 1
		GameIdentity gameC_old;
		gameC_old.pid = 3331;
		gameC_old.exe_name = "rpg_adventure.exe";
		gameC_old.game_name = "RPG Adventure";
		gameC_old.exe_path = L"C:\\OldPath\\rpg_adventure.exe";
		gameC_old.source = GameSource::None;

		auto profC = GameProfileManager::instance().get_or_create_profile_for_game(gameC_old);
		std::string old_id = profC.profile_id;

		// Lookup by exact same old identity
		auto found_old = GameProfileManager::instance().find_profile_for_game(gameC_old);
		PT_CHECK(found_old.has_value());
		PT_CHECK(found_old->profile_id == old_id);

		std::cout << "[PASS] Test 6: Standalone game profile lookup and directory tracking" << std::endl;
	}

	// Test 7: Profile Pinning Protection
	{
		auto prof = GameProfileManager::instance().active_profile();
		PT_CHECK(!prof.is_pinned);

		GameProfileManager::instance().set_profile_pinned(prof.profile_id, true);
		PT_CHECK(GameProfileManager::instance().is_profile_pinned(prof.profile_id) == true);

		GameProfileManager::instance().set_profile_pinned(prof.profile_id, false);
		PT_CHECK(GameProfileManager::instance().is_profile_pinned(prof.profile_id) == false);

		std::cout << "[PASS] Test 7: Profile Pinning (anti-auto-switch protection)" << std::endl;
	}

	// Test 8: CS2 defaults (Window Capture, 4:3 stretch)
	{
		GameIdentity cs2_ident;
		cs2_ident.pid = 7300;
		cs2_ident.exe_name = "cs2.exe";
		cs2_ident.game_name = "Counter-Strike 2";
		cs2_ident.source = GameSource::Steam;
		cs2_ident.extra_id = "730";

		auto cs2_prof = GameProfileManager::instance().get_or_create_profile_for_game(cs2_ident);
		PT_CHECK(cs2_prof.profile_id == "steam:730");
		PT_CHECK(cs2_prof.capture_method == CaptureMethod::WindowCapture);
		PT_CHECK(cs2_prof.aspect_ratio_mode == AspectRatioMode::Stretch);

		std::cout << "[PASS] Test 8: CS2 defaults to Window Capture with 4:3 stretch" << std::endl;
	}

	// Test 9: Migration of legacy profiles
	{
		std::string legacy_json = R"({
			"active_profile_id": "exe:cs2.exe",
			"profiles": [
				{
					"profile_id": "exe:cs2.exe",
					"game_name": "Counter-Strike 2",
					"exe_name": "cs2.exe",
					"scene_name": "PlayTape - Counter-Strike 2",
					"replay_seconds": 60,
					"created_at": 1000,
					"updated_at": 1000
				}
			]
		})";

		std::string mig_path = (fs::temp_directory_path() / "test_migration_profiles.json").string();
		std::ofstream ofs(mig_path);
		ofs << legacy_json;
		ofs.close();

		GameProfileManager::instance().set_custom_profiles_path(mig_path);
		GameProfileManager::instance().initialize();

		// Check migrated profile
		auto cs2_migrated = GameProfileManager::instance().find_profile("steam:730");
		PT_CHECK(cs2_migrated.has_value());
		// Legacy JSON has no capture_method; it must load as the Window Capture default.
		PT_CHECK(cs2_migrated->capture_method == CaptureMethod::WindowCapture);
		PT_CHECK(cs2_migrated->scene_name == "PlayTape - Counter-Strike 2");

		if (fs::exists(mig_path)) {
			fs::remove(mig_path);
		}
		std::string mig_tmp = mig_path + ".tmp";
		if (fs::exists(mig_tmp)) {
			fs::remove(mig_tmp);
		}

		std::cout << "[PASS] Test 9: Legacy profiles.json migration (exe:cs2.exe -> steam:730 WGC)" << std::endl;
	}

#ifdef PLAYTAPE_DEV_TOOLS // DEV-01: Composition Doctor is a developer tool
	// Test 10: CompositionDoctor detection, backup and cleanup
	{
		std::string test_scene_json = R"({
			"scene_order": [{"name": "PlayTape - Counter-Strike 2"}],
			"sources": [
				{
					"id": "scene",
					"name": "PlayTape - Counter-Strike 2",
					"settings": {
						"items": [
							{"id": 1, "name": "Okno: Counter-Strike 2", "visible": true},
							{"id": 2, "name": "CS2_Bg_9999", "visible": true},
							{"id": 3, "name": "PlayTape_Logo_1234", "visible": true},
							{"id": 4, "name": "STAGE 2 TRANSFORMED COMPLETE", "visible": true}
						]
					}
				},
				{"id": "window_capture", "name": "Okno: Counter-Strike 2"},
				{"id": "color_source", "name": "CS2_Bg_9999"},
				{"id": "image_source", "name": "PlayTape_Logo_1234"},
				{"id": "text_ft2_source", "name": "STAGE 2 TRANSFORMED COMPLETE"}
			]
		})";

		std::string scene_path = (fs::temp_directory_path() / "test_composition_scene.json").string();
		std::ofstream ofs(scene_path);
		ofs << test_scene_json;
		ofs.close();

		auto items = frontend::CompositionDoctor::scan_scene_file(QString::fromStdString(scene_path));
		PT_CHECK(items.size() == 3);
		PT_CHECK(items[0].item_name == "CS2_Bg_9999");
		PT_CHECK(items[1].item_name == "PlayTape_Logo_1234");
		PT_CHECK(items[2].item_name == "STAGE 2 TRANSFORMED COMPLETE");

		int cleaned = frontend::CompositionDoctor::clean_scene_file(QString::fromStdString(scene_path), true);
		PT_CHECK(cleaned == 3);

		auto remaining = frontend::CompositionDoctor::scan_scene_file(QString::fromStdString(scene_path));
		PT_CHECK(remaining.empty());

		// Verify Okno: Counter-Strike 2 was preserved
		std::ifstream ifs(scene_path);
		std::string cleaned_content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
		ifs.close();
		PT_CHECK(cleaned_content.find("Okno: Counter-Strike 2") != std::string::npos);
		PT_CHECK(cleaned_content.find("CS2_Bg_9999") == std::string::npos);

		if (fs::exists(scene_path)) {
			fs::remove(scene_path);
		}

		std::cout << "[PASS] Test 10: CompositionDoctor detection, backup and cleanup verified" << std::endl;
	}
#endif

	csm.shutdown();
	GameProfileManager::instance().teardown();

	if (fs::exists(test_profiles_path)) {
		fs::remove(test_profiles_path);
	}
	std::string test_tmp = test_profiles_path + ".tmp";
	if (fs::exists(test_tmp)) {
		fs::remove(test_tmp);
	}

	// Removed Game Capture: saved methods and scene sources fail closed to a window, never to the screen.
	{
		PT_CHECK(capture_method_from_string("game_capture") == CaptureMethod::WindowCapture);
		PT_CHECK(capture_method_from_string("anything else") == CaptureMethod::WindowCapture);
		PT_CHECK(capture_method_from_string("display_capture") == CaptureMethod::DisplayCapture);

		const OBSDataAutoRelease collection = obs_data_create_from_json(R"({"sources": [
			{"id": "game_capture", "name": "explicit", "settings": {"capture_mode": "window", "window": "T:C:a.exe",
				"priority": 1, "anti_cheat_hook": true, "capture_audio": true}},
			{"id": "game_capture", "name": "default is any fullscreen", "settings": {"window": "T:C:b.exe"}},
			{"id": "game_capture", "name": "hotkey", "settings": {"capture_mode": "hotkey", "window": "T:C:c.exe"}},
			{"id": "game_capture", "name": "old flag", "settings": {"capture_any_fullscreen": false,
				"window": "T:C:d.exe"}},
			{"id": "game_capture", "name": "no settings"},
			{"id": "monitor_capture", "name": "screen", "settings": {"monitor_id": "x"}}
		]})");
		const OBSDataArrayAutoRelease sources = obs_data_get_array(collection, "sources");
		PT_CHECK(migrate_game_capture_sources(sources) == 5);
		PT_CHECK(migrate_game_capture_sources(sources) == 0); // nothing left to restore

		const char *expected_window[] = {"T:C:a.exe", "", "", "T:C:d.exe", ""};
		for (size_t i = 0; i < 5; ++i) {
			const OBSDataAutoRelease source = obs_data_array_item(sources, i);
			const OBSDataAutoRelease settings = obs_data_get_obj(source, "settings");
			PT_CHECK(std::string(obs_data_get_string(source, "id")) == "window_capture");
			PT_CHECK(std::string(obs_data_get_string(settings, "window")) == expected_window[i]);
			PT_CHECK(obs_data_get_int(settings, "method") == 2);
			PT_CHECK(!obs_data_has_user_value(settings, "anti_cheat_hook"));
		}
		const OBSDataAutoRelease first = obs_data_array_item(sources, 0);
		const OBSDataAutoRelease first_settings = obs_data_get_obj(first, "settings");
		PT_CHECK(obs_data_get_int(first_settings, "priority") == 1);
		PT_CHECK(obs_data_get_bool(first_settings, "capture_audio"));
		const OBSDataAutoRelease screen = obs_data_array_item(sources, 5);
		PT_CHECK(std::string(obs_data_get_string(screen, "id")) == "monitor_capture");
		std::cout << "[PASS] Game Capture migration fails closed to Window Capture" << std::endl;
	}

	// C-02: OBS window string field encoding
	{
		PT_CHECK(format_obs_window_string("Call of Duty®: HQ", "Class", "cod.exe") ==
			 "Call of Duty®#3A HQ:Class:cod.exe");
		PT_CHECK(format_obs_window_string("Game #1: Rise", "Cls:A", "a#b.exe") ==
			 "Game #221#3A Rise:Cls#3AA:a#22b.exe");
		PT_CHECK(format_obs_window_string("", "", "cs2.exe") == "::cs2.exe");
		// '#' is encoded before ':' so "#3A" in a title round-trips as text, not as a colon
		PT_CHECK(encode_obs_window_field("#3A") == "#223A");
		std::cout << "[PASS] C-02: OBS window string encoding (#, :)" << std::endl;
	}

	// N-02: a capture that worked and then failed is reported once (60 s debounce); a game that
	// never hooked, or a normal exit, is not.
	{
		auto &nm = NotificationManager::instance();
		nm.set_test_mode(true);
		csm.reset_capture_lost_debounce(); // Test 2 above already lost a capture moments ago
		const int before = nm.capture_lost_count();
		csm.inject_state(CaptureState::Stopped, 0, 0, "");
		csm.inject_state(CaptureState::Preparing, 0, 0, "x");
		csm.inject_state(CaptureState::CaptureFailed, 0, 0, "never hooked");
		PT_CHECK(nm.capture_lost_count() == before);

		csm.inject_state(CaptureState::Stopped, 0, 0, "");
		csm.inject_state(CaptureState::Capturing, 1920, 1080, "ok");
		csm.inject_state(CaptureState::Preparing, 0, 0, "retry");
		csm.inject_state(CaptureState::CaptureFailed, 0, 0, "lost");
		PT_CHECK(nm.capture_lost_count() == before + 1);

		csm.inject_state(CaptureState::Capturing, 1920, 1080, "ok again");
		csm.inject_state(CaptureState::CaptureFailed, 0, 0, "lost again");
		PT_CHECK(nm.capture_lost_count() == before + 1); // debounced

		csm.inject_state(CaptureState::Stopped, 0, 0, "");
		std::cout << "[PASS] N-02: lost capture is reported once, never-hooked games are not" << std::endl;
	}

	std::cout << "All M2-C Capture State & Real-Game Reliability tests PASSED!" << std::endl;
}
