#include "core/game_profile_manager.hpp"
#include "core/game_identity.hpp"
#include "core/logger.hpp"

#include <iostream>
#include <cassert>
#include <filesystem>

using namespace playtape;
using namespace playtape::core;

void run_game_profile_tests()
{
	std::cout << "\n=== Running M2-B Game Profile Manager Tests ===" << std::endl;

	std::string test_path = (std::filesystem::temp_directory_path() / "test_m2b_profiles.json").string();
	if (std::filesystem::exists(test_path)) {
		std::filesystem::remove(test_path);
	}

	auto &mgr = GameProfileManager::instance();
	mgr.set_custom_profiles_path(test_path);
	bool init_ok = mgr.initialize();
	assert(init_ok);
	assert(mgr.active_profile_id() == "default");
	assert(mgr.profiles().size() == 1);
	std::cout << "[PASS] Initialization and default profile creation" << std::endl;

	// Test 1: ID generation
	GameIdentity steam_id;
	steam_id.game_name = "Counter-Strike 2";
	steam_id.exe_name = "cs2.exe";
	steam_id.extra_id = "730";
	steam_id.source = GameSource::Steam;
	assert(GameProfileManager::make_profile_id(steam_id) == "steam:730");

	GameIdentity epic_id;
	epic_id.game_name = "Fortnite";
	epic_id.exe_name = "FortniteClient-Win64-Shipping.exe";
	epic_id.extra_id = "Fortnite";
	epic_id.source = GameSource::EpicGames;
	assert(GameProfileManager::make_profile_id(epic_id) == "epic:Fortnite");

	GameIdentity exe_id;
	exe_id.game_name = "Cyberpunk 2077";
	exe_id.exe_name = "Cyberpunk2077.exe";
	exe_id.source = GameSource::ManualCustom;
	assert(GameProfileManager::make_profile_id(exe_id) == "exe:cyberpunk2077.exe");
	std::cout << "[PASS] Stable profile ID generation (Steam, Epic, Standalone)" << std::endl;

	// Test 2: Get or create profile
	GameProfile cs2_profile = mgr.get_or_create_profile_for_game(steam_id);
	assert(cs2_profile.profile_id == "steam:730");
	assert(cs2_profile.game_name == "Counter-Strike 2");
	assert(cs2_profile.scene_name == "PlayTape - Counter-Strike 2");
	assert(mgr.profiles().size() == 2);
	std::cout << "[PASS] Get or create profile for detected game" << std::endl;

	// Test 3: Standalone game profile
	GameProfile cp_profile = mgr.get_or_create_profile_for_game(exe_id);
	assert(cp_profile.profile_id == "exe:cyberpunk2077.exe");
	assert(mgr.profiles().size() == 3);

	// Test 4: Query by scene
	auto found = mgr.find_profile_by_scene("PlayTape - Counter-Strike 2");
	assert(found.has_value());
	assert(found->profile_id == "steam:730");
	std::cout << "[PASS] Lookup profile by OBS scene name" << std::endl;

	// Test 5: Listener notification
	bool callback_called = false;
	std::string notified_id;
	mgr.add_profile_listener(&test_path, [&](const GameProfile &p) {
		callback_called = true;
		notified_id = p.profile_id;
	});

	mgr.apply_profile("steam:730");
	assert(mgr.active_profile_id() == "steam:730");
	assert(callback_called);
	assert(notified_id == "steam:730");
	mgr.remove_profile_listener(&test_path);
	std::cout << "[PASS] Profile activation and listener notification" << std::endl;

	// Test 6: Persistence across manager re-initialization
	mgr.teardown();

	auto &mgr2 = GameProfileManager::instance();
	mgr2.set_custom_profiles_path(test_path);
	mgr2.initialize();
	assert(mgr2.profiles().size() == 3);
	assert(mgr2.active_profile_id() == "steam:730");
	auto reloaded_cs2 = mgr2.find_profile("steam:730");
	assert(reloaded_cs2.has_value());
	assert(reloaded_cs2->game_name == "Counter-Strike 2");
	std::cout << "[PASS] JSON persistence across manager restarts" << std::endl;

	// Test 7: Deletion constraints
	assert(!mgr2.delete_profile("default")); // cannot delete default
	assert(mgr2.delete_profile("exe:cyberpunk2077.exe"));
	assert(mgr2.profiles().size() == 2);
	assert(!mgr2.find_profile("exe:cyberpunk2077.exe").has_value());
	std::cout << "[PASS] Safe profile deletion and default protection" << std::endl;

	// Test 8: M5-F Per-Game Defaults (CS2 Stretched, LoL Client Window, LoL Game Hook)
	GameIdentity cs2_ident;
	cs2_ident.game_name = "Counter-Strike 2";
	cs2_ident.exe_name = "cs2.exe";
	cs2_ident.source = GameSource::Steam;
	cs2_ident.extra_id = "730";
	GameProfile cs2_p = mgr2.get_or_create_profile_for_game(cs2_ident);
	assert(cs2_p.capture_method == CaptureMethod::GameCapture);
	assert(cs2_p.aspect_ratio_mode == AspectRatioMode::Stretch);

	GameIdentity lol_client_ident;
	lol_client_ident.game_name = "League of Legends Client";
	lol_client_ident.exe_name = "leagueclientux.exe";
	lol_client_ident.source = GameSource::KnownList;
	GameProfile lol_client_p = mgr2.get_or_create_profile_for_game(lol_client_ident);
	assert(lol_client_p.capture_method == CaptureMethod::WindowCapture);
	assert(lol_client_p.aspect_ratio_mode == AspectRatioMode::Fit);

	GameIdentity lol_game_ident;
	lol_game_ident.game_name = "League of Legends";
	lol_game_ident.exe_name = "league of legends.exe";
	lol_game_ident.source = GameSource::KnownList;
	GameProfile lol_game_p = mgr2.get_or_create_profile_for_game(lol_game_ident);
	assert(lol_game_p.capture_method == CaptureMethod::GameCapture);
	assert(lol_game_p.aspect_ratio_mode == AspectRatioMode::Fit);
	std::cout << "[PASS] M5-F Per-Game Defaults (CS2 Stretch, LoL Client Window, LoL Game Hook)" << std::endl;

	// Test 9: M5-F Crop Settings & Manual Override Persistence
	mgr2.update_crop_settings(cs2_p.profile_id, 10, 20, 30, 40);
	mgr2.update_aspect_ratio_mode(cs2_p.profile_id, AspectRatioMode::Manual);
	auto updated_cs2 = mgr2.find_profile(cs2_p.profile_id);
	assert(updated_cs2.has_value());
	assert(updated_cs2->crop_left == 10);
	assert(updated_cs2->crop_top == 20);
	assert(updated_cs2->crop_right == 30);
	assert(updated_cs2->crop_bottom == 40);
	assert(updated_cs2->aspect_ratio_mode == AspectRatioMode::Manual);
	assert(updated_cs2->manual_override == true);

	// Teardown and reload to test disk persistence
	mgr2.teardown();

	auto &mgr3 = GameProfileManager::instance();
	mgr3.set_custom_profiles_path(test_path);
	mgr3.initialize();
	auto reloaded_crop = mgr3.find_profile(cs2_p.profile_id);
	assert(reloaded_crop.has_value());
	assert(reloaded_crop->crop_left == 10);
	assert(reloaded_crop->crop_top == 20);
	assert(reloaded_crop->crop_right == 30);
	assert(reloaded_crop->crop_bottom == 40);
	assert(reloaded_crop->aspect_ratio_mode == AspectRatioMode::Manual);
	assert(reloaded_crop->manual_override == true);
	std::cout << "[PASS] M5-F Crop and Manual Override Disk Persistence" << std::endl;

	mgr3.teardown();
	if (std::filesystem::exists(test_path)) {
		std::filesystem::remove(test_path);
	}
	std::cout << "All M2-B / M5-F Game Profile Manager tests PASSED!" << std::endl;
}
