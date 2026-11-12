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

	mgr2.teardown();
	if (std::filesystem::exists(test_path)) {
		std::filesystem::remove(test_path);
	}
	std::cout << "All M2-B Game Profile Manager tests PASSED!" << std::endl;
}
