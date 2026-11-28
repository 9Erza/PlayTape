#include "core/audio_manager.hpp"
#include "core/game_profile_manager.hpp"
#include "core/config.hpp"
#include "core/logger.hpp"

#include "pt_check.hpp"
#include <iostream>
#include <filesystem>
#include <cmath>

namespace fs = std::filesystem;
using namespace playtape;
using namespace playtape::core;

void run_audio_manager_tests()
{
	std::cout << "\n=== Running M2-D Audio Manager & Native Mixer Tests ===" << std::endl;

	std::string test_profiles_path = (fs::temp_directory_path() / "test_m2d_profiles.json").string();
	if (fs::exists(test_profiles_path)) {
		fs::remove(test_profiles_path);
	}

	GameProfileManager::instance().set_custom_profiles_path(test_profiles_path);
	GameProfileManager::instance().initialize();

	AudioManager &am = AudioManager::instance();
	am.set_test_mode(true);
	bool init_ok = am.initialize();
	PT_CHECK(init_ok);
	PT_CHECK(am.is_initialized());
	std::cout << "[PASS] Test 1: AudioManager initialized successfully in test mode" << std::endl;

	// Test 2: Privacy Defaults
	{
		// Microphone must be OFF/muted by default
		PT_CHECK(!am.is_mic_enabled());
		PT_CHECK(am.is_mic_muted());

		// Desktop system audio must be OFF by default
		PT_CHECK(!am.is_system_audio_enabled());
		PT_CHECK(am.get_system_audio_status_text() == "Wyłączony (ochrona prywatności)");
		PT_CHECK(am.get_mic_status_text() == "Wyciszony (Wyłączony)");

		std::cout << "[PASS] Test 2: Privacy Defaults verified (Mic OFF, Desktop Audio OFF)" << std::endl;
	}

	// Test 2b: System audio mute/volume state (UX-22b)
	{
		am.set_system_audio_muted(true);
		PT_CHECK(am.is_system_audio_muted());
		am.set_system_audio_muted(false);
		PT_CHECK(!am.is_system_audio_muted());
		am.set_system_audio_volume(0.5f);
		PT_CHECK(std::abs(am.get_system_audio_volume() - 0.5f) < 0.01f);
		am.set_system_audio_volume(1.0f);
		std::cout << "[PASS] Test 2b: System audio mute and volume state" << std::endl;
	}

	// Test 3: Game Audio Process Mapping & Lifetime
	{
		PT_CHECK(am.get_game_audio_status_text() == "Oczekiwanie na grę");

		GameIdentity cs2_ident;
		cs2_ident.game_name = "Counter-Strike 2";
		cs2_ident.exe_name = "cs2.exe";
		cs2_ident.source = GameSource::Steam;
		cs2_ident.extra_id = "730";

		GameProfile cs2_prof;
		cs2_prof.profile_id = "steam:730";
		cs2_prof.game_name = "Counter-Strike 2";
		cs2_prof.exe_name = "cs2.exe";
		cs2_prof.game_audio_volume = 0.85f;
		cs2_prof.game_audio_muted = false;

		am.update_game_audio(cs2_ident, cs2_prof);
		PT_CHECK(am.get_game_audio_status_text() == "Aktywne: cs2.exe");
		PT_CHECK(std::abs(am.get_game_audio_volume() - 0.85f) < 0.01f);
		PT_CHECK(!am.is_game_audio_muted());

		// Clear on game exit
		am.clear_game_audio();
		PT_CHECK(am.get_game_audio_status_text() == "Oczekiwanie na grę");

		std::cout << "[PASS] Test 3: Game Audio process mapping, volume and session exit verified" << std::endl;
	}

	// Test 4: Microphone Controls & Hotkey Modes (PTT / PTM / Toggle)
	{
		// Enable mic
		am.set_mic_enabled(true);
		PT_CHECK(am.is_mic_enabled());
		PT_CHECK(!am.is_mic_muted());
		PT_CHECK(am.get_mic_status_text() == "Aktywny");

		// Adjust volume
		am.set_mic_volume(0.75f);
		PT_CHECK(std::abs(am.get_mic_volume() - 0.75f) < 0.01f);

		// Test Toggle Mute Hotkey
		am.set_mic_hotkey_mode(MicHotkeyMode::ToggleMute);
		am.handle_mic_hotkey_event(true); // Press toggle -> turns off
		PT_CHECK(!am.is_mic_enabled());
		PT_CHECK(am.is_mic_muted());

		am.handle_mic_hotkey_event(true); // Press toggle again -> turns on
		PT_CHECK(am.is_mic_enabled());
		PT_CHECK(!am.is_mic_muted());

		// Test Push-to-Talk Hotkey
		am.set_mic_hotkey_mode(MicHotkeyMode::PushToTalk);
		// When PTT mode is active, mic is muted until button is pressed
		am.handle_mic_hotkey_event(false); // Key released
		PT_CHECK(am.is_mic_muted());

		am.handle_mic_hotkey_event(true);  // Key pressed
		PT_CHECK(!am.is_mic_muted());

		am.handle_mic_hotkey_event(false); // Key released again
		PT_CHECK(am.is_mic_muted());

		// Test Push-to-Mute Hotkey
		am.set_mic_hotkey_mode(MicHotkeyMode::PushToMute);
		am.handle_mic_hotkey_event(false); // Key not pressed -> mic active
		PT_CHECK(!am.is_mic_muted());

		am.handle_mic_hotkey_event(true);  // Key pressed -> mic muted
		PT_CHECK(am.is_mic_muted());

		// Disconnected device detection
		am.set_mic_device("disconnected_usb_device_guid_12345");
		PT_CHECK(!am.is_mic_device_connected());
		PT_CHECK(am.get_mic_status_text() == "Urządzenie odłączone");

		// Restore default device
		am.set_mic_device("default");
		PT_CHECK(am.is_mic_device_connected());

		std::cout << "[PASS] Test 4: Microphone controls, Toggle, PTT, PTM, and disconnect check verified" << std::endl;
	}

	// Test 5: Voice Preset and Native Filter toggles
	{
		PT_CHECK(am.apply_voice_preset(true));
		PT_CHECK(am.is_voice_preset_enabled());

		PT_CHECK(am.set_filter_enabled("noise_gate_filter", true));
		PT_CHECK(am.apply_voice_preset(false));
		PT_CHECK(!am.is_voice_preset_enabled());

		std::cout << "[PASS] Test 5: Voice Preset & Native Filters configuration verified" << std::endl;
	}

	// Test 6: Audio Track Modes
	{
		am.set_audio_track_mode(AudioTrackMode::Standard);
		PT_CHECK(am.get_audio_track_mode() == AudioTrackMode::Standard);

		am.set_audio_track_mode(AudioTrackMode::MultiTrack);
		PT_CHECK(am.get_audio_track_mode() == AudioTrackMode::MultiTrack);

		// Restore Standard mode
		am.set_audio_track_mode(AudioTrackMode::Standard);

		std::cout << "[PASS] Test 6: Audio Track Modes (Standard vs MultiTrack) verified" << std::endl;
	}

	// Test 7: Game Profile Audio Persistence
	{
		GameProfile p;
		p.profile_id = "steam:570";
		p.game_name = "Dota 2";
		p.exe_name = "dota2.exe";
		p.game_audio_volume = 0.65f;
		p.game_audio_muted = true;
		p.mic_enabled_override = true;
		p.mic_enabled = true;
		p.mic_volume_override = 0.90f;
		p.system_audio_enabled = true;

		GameProfileManager::instance().save_or_update_profile(p);

		auto loaded = GameProfileManager::instance().find_profile("steam:570");
		PT_CHECK(loaded.has_value());
		PT_CHECK(std::abs(loaded->game_audio_volume - 0.65f) < 0.01f);
		PT_CHECK(loaded->game_audio_muted == true);
		PT_CHECK(loaded->mic_enabled_override == true);
		PT_CHECK(loaded->mic_enabled == true);
		PT_CHECK(std::abs(loaded->mic_volume_override - 0.90f) < 0.01f);
		PT_CHECK(loaded->system_audio_enabled == true);

		std::cout << "[PASS] Test 7: GameProfile audio persistence and JSON roundtrip verified" << std::endl;
	}

	// Test 8: FNV-1a 32-bit Collision Protection with Direct Path Verification
	{
		GameProfile p1;
		p1.profile_id = "exe:game.exe:11111111";
		p1.game_name = "Game Version A";
		p1.exe_name = "game.exe";
		p1.install_dir = "c:/games/version_a";
		GameProfileManager::instance().save_or_update_profile(p1);

		GameProfile p2;
		p2.profile_id = "exe:game.exe:22222222";
		p2.game_name = "Game Version B";
		p2.exe_name = "game.exe";
		p2.install_dir = "d:/steam/version_b";
		GameProfileManager::instance().save_or_update_profile(p2);

		GameIdentity ident_b;
		ident_b.exe_name = "game.exe";
		ident_b.exe_path = L"d:\\steam\\version_b\\game.exe";
		ident_b.source = GameSource::None;

		auto matched = GameProfileManager::instance().find_profile_for_game(ident_b);
		PT_CHECK(matched.has_value());
		PT_CHECK(matched->profile_id == "exe:game.exe:22222222");
		PT_CHECK(matched->game_name == "Game Version B");

		std::cout << "[PASS] Test 8: FNV-1a collision resistance & path normalization verified" << std::endl;
	}

	// Test 9: Volmeter Level Readings & Clipping Detection
	{
		// Non-clipping signal: -12 dB magnitude, -3 dB peak
		am.inject_levels(2, -12.0f, -3.0f, false);
		AudioChannelLevels lvl = am.get_game_audio_levels();
		PT_CHECK(std::abs(lvl.magnitude - (-12.0f)) < 0.01f);
		PT_CHECK(std::abs(lvl.peak - (-3.0f)) < 0.01f);
		PT_CHECK(!lvl.clipping);

		// Clipping signal: -0.05 dB peak
		am.inject_levels(2, -2.0f, -0.05f, true);
		AudioChannelLevels clip_lvl = am.get_game_audio_levels();
		PT_CHECK(clip_lvl.clipping);

		std::cout << "[PASS] Test 9: Audio meter levels and clipping detection verified" << std::endl;
	}

	if (fs::exists(test_profiles_path)) {
		fs::remove(test_profiles_path);
	}

	std::cout << "All M2-D Audio Manager tests passed successfully!\n" << std::endl;
}
