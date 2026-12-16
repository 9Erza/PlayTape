#include "core/game_profile_manager.hpp"
#include "core/game_identity.hpp"
#include "core/logger.hpp"

#include <iostream>
#include "pt_check.hpp"
#include <filesystem>
#include <fstream>

using namespace playtape;
using namespace playtape::core;

namespace {

namespace fs = std::filesystem;

// QA-15a: each case works on its own profiles file and leaves the manager torn down.
struct ProfileSandbox {
	fs::path dir = fs::temp_directory_path() / "playtape_profiles_qa15";
	std::string file = (dir / "profiles.json").string();

	ProfileSandbox()
	{
		fs::remove_all(dir);
		fs::create_directories(dir);
		GameProfileManager::instance().set_custom_profiles_path(file);
	}
	~ProfileSandbox()
	{
		GameProfileManager::instance().teardown();
		fs::remove_all(dir);
	}

	GameIdentity installed_game(const char *folder, const char *exe) const
	{
		fs::create_directories(dir / folder);
		std::ofstream(dir / folder / exe) << "x";
		GameIdentity identity;
		identity.game_name = "Indie";
		identity.exe_name = exe;
		identity.exe_path = (dir / folder / exe).wstring();
		identity.source = GameSource::ManualCustom;
		return identity;
	}
};

GameProfile every_field_changed()
{
	GameProfile p;
	p.profile_id = "steam:570";
	p.game_name = "Dota 2";
	p.exe_name = "dota2.exe";
	p.install_dir = "c:/games/dota";
	p.scene_name = "PlayTape - Dota 2";
	p.replay_seconds = 90;
	p.capture_method = CaptureMethod::WindowCapture;
	p.active_capture_method = CaptureMethod::DisplayCapture;
	p.aspect_ratio_mode = AspectRatioMode::Fill;
	p.crop_left = 1;
	p.crop_top = 2;
	p.crop_right = 3;
	p.crop_bottom = 4;
	p.auto_fit_mode = false;
	p.manual_override = true;
	p.is_pinned = true;
	p.notes = "note";
	p.game_audio_volume = 0.5f;
	p.game_audio_muted = true;
	p.mic_enabled_override = true;
	p.mic_enabled = true;
	p.mic_volume_override = 1.5f;
	p.system_audio_enabled = true;
	p.created_at = 123;
	return p;
}

void check_video_fields(const GameProfile &a, const GameProfile &b)
{
	PT_CHECK(a.replay_seconds == b.replay_seconds);
	PT_CHECK(a.capture_method == b.capture_method);
	PT_CHECK(a.active_capture_method == b.active_capture_method);
	PT_CHECK(a.aspect_ratio_mode == b.aspect_ratio_mode);
	PT_CHECK(a.crop_left == b.crop_left && a.crop_top == b.crop_top);
	PT_CHECK(a.crop_right == b.crop_right && a.crop_bottom == b.crop_bottom);
	PT_CHECK(a.auto_fit_mode == b.auto_fit_mode);
	PT_CHECK(a.manual_override == b.manual_override && a.is_pinned == b.is_pinned);
}

void check_audio_fields(const GameProfile &a, const GameProfile &b)
{
	PT_CHECK(a.game_audio_volume == b.game_audio_volume);
	PT_CHECK(a.game_audio_muted == b.game_audio_muted);
	PT_CHECK(a.mic_enabled_override == b.mic_enabled_override && a.mic_enabled == b.mic_enabled);
	PT_CHECK(a.mic_volume_override == b.mic_volume_override);
	PT_CHECK(a.system_audio_enabled == b.system_audio_enabled);
}

void test_every_field_survives_restart()
{
	ProfileSandbox box;
	auto &mgr = GameProfileManager::instance();
	mgr.initialize();
	const GameProfile saved = every_field_changed();
	mgr.save_or_update_profile(saved);
	mgr.teardown();
	mgr.initialize();

	const auto loaded = mgr.find_profile(saved.profile_id);
	PT_CHECK(loaded.has_value());
	PT_CHECK(loaded->game_name == saved.game_name && loaded->exe_name == saved.exe_name);
	PT_CHECK(loaded->install_dir == saved.install_dir && loaded->scene_name == saved.scene_name);
	PT_CHECK(loaded->notes == saved.notes && loaded->created_at == saved.created_at);
	check_video_fields(*loaded, saved);
	check_audio_fields(*loaded, saved);
}

void test_legacy_file_from_temporary_copy()
{
	ProfileSandbox box;
	// Only the temporary file exists, as after an interrupted save.
	std::ofstream(box.file + ".tmp")
		<< R"({"profiles":[{"profile_id":"exe:cs2.exe","exe_name":"cs2.exe","capture_method":"wgc"}]})";
	auto &mgr = GameProfileManager::instance();
	mgr.initialize();

	const auto cs2 = mgr.find_profile("steam:730");
	PT_CHECK(cs2.has_value());
	PT_CHECK(cs2->active_capture_method == CaptureMethod::WindowCapture);
	PT_CHECK(cs2->auto_fit_mode && cs2->game_audio_volume == 1.0f);
	PT_CHECK(cs2->mic_volume_override == -1.0f && cs2->replay_seconds == 0);
	PT_CHECK(mgr.find_profile("default").has_value());
}

void test_moved_game_keeps_its_profile()
{
	ProfileSandbox box;
	auto &mgr = GameProfileManager::instance();
	mgr.initialize();
	const GameIdentity old_place = box.installed_game("old", "game.exe");
	const std::string old_id = mgr.get_or_create_profile_for_game(old_place).profile_id;
	mgr.set_active_profile_id(old_id);
	fs::remove_all(box.dir / "old");
	const GameIdentity new_place = box.installed_game("new", "game.exe");

	const auto moved = mgr.find_profile_for_game(new_place);
	PT_CHECK(moved.has_value());
	PT_CHECK(moved->profile_id == GameProfileManager::make_profile_id(new_place));
	PT_CHECK(mgr.active_profile_id() == moved->profile_id);
	PT_CHECK(!mgr.find_profile(old_id).has_value());
}

void test_same_exe_in_two_folders_stays_separate()
{
	ProfileSandbox box;
	auto &mgr = GameProfileManager::instance();
	mgr.initialize();
	const GameIdentity first = box.installed_game("a", "game.exe");
	const GameIdentity second = box.installed_game("b", "game.exe");
	mgr.get_or_create_profile_for_game(first);

	PT_CHECK(!mgr.find_profile_for_game(second).has_value());
	mgr.get_or_create_profile_for_game(second);
	PT_CHECK(mgr.profiles().size() == 3);
	PT_CHECK(mgr.find_profile_for_game(first)->profile_id != mgr.find_profile_for_game(second)->profile_id);
}

void save_with_crop(GameProfile profile)
{
	profile.crop_left = 10;
	profile.crop_top = 20;
	profile.crop_right = 30;
	profile.crop_bottom = 40;
	GameProfileManager::instance().save_or_update_profile(profile);
}

void run_profile_compatibility_tests()
{
	test_every_field_survives_restart();
	test_legacy_file_from_temporary_copy();
	test_moved_game_keeps_its_profile();
	test_same_exe_in_two_folders_stays_separate();
	std::cout << "[PASS] QA-15a profile storage and matching compatibility" << std::endl;
}

} // namespace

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
	PT_CHECK(init_ok);
	PT_CHECK(mgr.active_profile_id() == "default");
	PT_CHECK(mgr.profiles().size() == 1);
	std::cout << "[PASS] Initialization and default profile creation" << std::endl;

	// Test 1: ID generation
	GameIdentity steam_id;
	steam_id.game_name = "Counter-Strike 2";
	steam_id.exe_name = "cs2.exe";
	steam_id.extra_id = "730";
	steam_id.source = GameSource::Steam;
	PT_CHECK(GameProfileManager::make_profile_id(steam_id) == "steam:730");

	GameIdentity epic_id;
	epic_id.game_name = "Fortnite";
	epic_id.exe_name = "FortniteClient-Win64-Shipping.exe";
	epic_id.extra_id = "Fortnite";
	epic_id.source = GameSource::EpicGames;
	PT_CHECK(GameProfileManager::make_profile_id(epic_id) == "epic:Fortnite");

	GameIdentity exe_id;
	exe_id.game_name = "Cyberpunk 2077";
	exe_id.exe_name = "Cyberpunk2077.exe";
	exe_id.source = GameSource::ManualCustom;
	PT_CHECK(GameProfileManager::make_profile_id(exe_id) == "exe:cyberpunk2077.exe");
	std::cout << "[PASS] Stable profile ID generation (Steam, Epic, Standalone)" << std::endl;

	// Test 2: Get or create profile
	GameProfile cs2_profile = mgr.get_or_create_profile_for_game(steam_id);
	PT_CHECK(cs2_profile.profile_id == "steam:730");
	PT_CHECK(cs2_profile.game_name == "Counter-Strike 2");
	PT_CHECK(cs2_profile.scene_name == "PlayTape - Counter-Strike 2");
	PT_CHECK(mgr.profiles().size() == 2);
	std::cout << "[PASS] Get or create profile for detected game" << std::endl;

	// Test 3: Standalone game profile
	GameProfile cp_profile = mgr.get_or_create_profile_for_game(exe_id);
	PT_CHECK(cp_profile.profile_id == "exe:cyberpunk2077.exe");
	PT_CHECK(mgr.profiles().size() == 3);

	// Test 5: Listener notification
	bool callback_called = false;
	std::string notified_id;
	mgr.add_profile_listener(&test_path, [&](const GameProfile &p) {
		callback_called = true;
		notified_id = p.profile_id;
	});

	mgr.apply_profile("steam:730");
	PT_CHECK(mgr.active_profile_id() == "steam:730");
	PT_CHECK(callback_called);
	PT_CHECK(notified_id == "steam:730");
	mgr.remove_profile_listener(&test_path);
	std::cout << "[PASS] Profile activation and listener notification" << std::endl;

	// Test 6: Persistence across manager re-initialization
	mgr.teardown();

	auto &mgr2 = GameProfileManager::instance();
	mgr2.set_custom_profiles_path(test_path);
	mgr2.initialize();
	PT_CHECK(mgr2.profiles().size() == 3);
	PT_CHECK(mgr2.active_profile_id() == "steam:730");
	auto reloaded_cs2 = mgr2.find_profile("steam:730");
	PT_CHECK(reloaded_cs2.has_value());
	PT_CHECK(reloaded_cs2->game_name == "Counter-Strike 2");
	std::cout << "[PASS] JSON persistence across manager restarts" << std::endl;

	// Test 7: Deletion constraints
	PT_CHECK(!mgr2.delete_profile("default")); // cannot delete default
	PT_CHECK(mgr2.delete_profile("exe:cyberpunk2077.exe"));
	PT_CHECK(mgr2.profiles().size() == 2);
	PT_CHECK(!mgr2.find_profile("exe:cyberpunk2077.exe").has_value());
	std::cout << "[PASS] Safe profile deletion and default protection" << std::endl;

	// Test 8: M5-F Per-Game Defaults (CS2 Stretched, LoL Client Window, LoL Game Window)
	GameIdentity cs2_ident;
	cs2_ident.game_name = "Counter-Strike 2";
	cs2_ident.exe_name = "cs2.exe";
	cs2_ident.source = GameSource::Steam;
	cs2_ident.extra_id = "730";
	GameProfile cs2_p = mgr2.get_or_create_profile_for_game(cs2_ident);
	PT_CHECK(cs2_p.capture_method == CaptureMethod::WindowCapture);
	PT_CHECK(cs2_p.aspect_ratio_mode == AspectRatioMode::Stretch);

	GameIdentity lol_client_ident;
	lol_client_ident.game_name = "League of Legends Client";
	lol_client_ident.exe_name = "leagueclientux.exe";
	lol_client_ident.source = GameSource::KnownList;
	GameProfile lol_client_p = mgr2.get_or_create_profile_for_game(lol_client_ident);
	PT_CHECK(lol_client_p.capture_method == CaptureMethod::WindowCapture);
	PT_CHECK(lol_client_p.aspect_ratio_mode == AspectRatioMode::Fit);

	GameIdentity lol_game_ident;
	lol_game_ident.game_name = "League of Legends";
	lol_game_ident.exe_name = "league of legends.exe";
	lol_game_ident.source = GameSource::KnownList;
	GameProfile lol_game_p = mgr2.get_or_create_profile_for_game(lol_game_ident);
	PT_CHECK(lol_game_p.capture_method == CaptureMethod::WindowCapture);
	PT_CHECK(lol_game_p.aspect_ratio_mode == AspectRatioMode::Fit);
	std::cout << "[PASS] M5-F Per-Game Defaults (CS2 Stretch, LoL Client Window, LoL Game Window)" << std::endl;

	// Test 9: M5-F Crop Settings & Manual Override Persistence
	save_with_crop(cs2_p);
	mgr2.update_aspect_ratio_mode(cs2_p.profile_id, AspectRatioMode::Manual);
	auto updated_cs2 = mgr2.find_profile(cs2_p.profile_id);
	PT_CHECK(updated_cs2.has_value());
	PT_CHECK(updated_cs2->crop_left == 10);
	PT_CHECK(updated_cs2->crop_top == 20);
	PT_CHECK(updated_cs2->crop_right == 30);
	PT_CHECK(updated_cs2->crop_bottom == 40);
	PT_CHECK(updated_cs2->aspect_ratio_mode == AspectRatioMode::Manual);
	PT_CHECK(updated_cs2->manual_override == true);

	// Teardown and reload to test disk persistence
	mgr2.teardown();

	auto &mgr3 = GameProfileManager::instance();
	mgr3.set_custom_profiles_path(test_path);
	mgr3.initialize();
	auto reloaded_crop = mgr3.find_profile(cs2_p.profile_id);
	PT_CHECK(reloaded_crop.has_value());
	PT_CHECK(reloaded_crop->crop_left == 10);
	PT_CHECK(reloaded_crop->crop_top == 20);
	PT_CHECK(reloaded_crop->crop_right == 30);
	PT_CHECK(reloaded_crop->crop_bottom == 40);
	PT_CHECK(reloaded_crop->aspect_ratio_mode == AspectRatioMode::Manual);
	PT_CHECK(reloaded_crop->manual_override == true);
	std::cout << "[PASS] M5-F Crop and Manual Override Disk Persistence" << std::endl;

	mgr3.teardown();
	if (std::filesystem::exists(test_path)) {
		std::filesystem::remove(test_path);
	}
	run_profile_compatibility_tests();
	std::cout << "All M2-B / M5-F Game Profile Manager tests PASSED!" << std::endl;
}
