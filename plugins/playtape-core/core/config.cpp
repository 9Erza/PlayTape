#include "config.hpp"
#include "path_utils.hpp"
#include "logger.hpp"
#include "main_thread.hpp"

#include <obs-module.h>
#include <obs-data.h>
#include <util/bmem.h>
#include <util/platform.h>
#include <filesystem>

using playtape::core::to_path;
using playtape::core::to_utf8;

namespace playtape {

Config &Config::instance()
{
	static Config s_instance;
	return s_instance;
}

bool Config::load()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!obs_current_module()) {
		if (config_path_.empty()) {
			config_path_ = to_utf8((std::filesystem::temp_directory_path() / "playtape_test_config.json"));
		}
	} else {
		char *path = obs_module_config_path("config.json");
		if (!path) {
			Logger::warning("Could not determine config path, using default settings.");
			return false;
		}
		config_path_ = path;
		bfree(path);
	}

	obs_data_t *data = obs_data_create_from_json_file(config_path_.c_str());
	if (!data) {
		Logger::info("No existing configuration file found at " + config_path_ + ", creating default.");
		save();
		return true;
	}

	obs_data_set_default_bool(data, "enabled", true);
	obs_data_set_default_bool(data, "auto_replay_buffer", true);
	obs_data_set_default_int(data, "replay_buffer_seconds", 60);
	obs_data_set_default_int(data, "replay_grace_period_seconds", 5);
	obs_data_set_default_bool(data, "manual_override_enabled", true);
	obs_data_set_default_bool(data, "auto_save_on_game_exit", false);
	obs_data_set_default_bool(data, "clips_in_game_folders", false);
	obs_data_set_default_int(data, "library_limit_gb", 0);
	obs_data_set_default_bool(data, "name_clips_after_game", true);
	obs_data_set_default_int(data, "short_clip_seconds", 30);
	obs_data_set_default_bool(data, "migrated_obs_defaults_v1", false);
	obs_data_set_default_bool(data, "show_diagnostics_dock", true);
	obs_data_set_default_string(data, "language", "auto");
	obs_data_set_default_bool(data, "game_discovery_enabled", true);
	obs_data_set_default_bool(data, "classic_ui", false);
	obs_data_set_default_bool(data, "studio_advanced_visible", false);
	obs_data_set_default_bool(data, "first_run_completed", false);

	// Audio defaults (M2-D)
	obs_data_set_default_string(data, "mic_device_id", "default");
	obs_data_set_default_bool(data, "mic_enabled", false); // Privacy default: OFF
	obs_data_set_default_double(data, "mic_volume", 1.0);
	obs_data_set_default_string(data, "mic_hotkey_mode", "toggle");
	obs_data_set_default_string(data, "mic_hotkey_key", "F11");
	obs_data_set_default_bool(data, "mic_voice_preset_enabled", false);
	obs_data_set_default_bool(data, "system_audio_enabled", false); // Privacy default: OFF
	obs_data_set_default_double(data, "system_audio_volume", 1.0);
	obs_data_set_default_string(data, "audio_track_mode", "standard");
	obs_data_set_default_string(data, "recordings_path", "");
	obs_data_set_default_bool(data, "minimize_to_tray_on_close", true);
	obs_data_set_default_bool(data, "start_minimized_to_tray", false);
	obs_data_set_default_bool(data, "autostart_with_windows", false);
	obs_data_set_default_bool(data, "notifications_enabled", true);
	obs_data_set_default_bool(data, "notify_on_replay_saved", true);
	obs_data_set_default_bool(data, "notify_on_errors", true);
	obs_data_set_default_bool(data, "notify_on_low_disk", true);
	obs_data_set_default_bool(data, "sound_on_save", true);
	obs_data_set_default_bool(data, "ingame_toast_enabled", true);
	obs_data_set_default_bool(data, "sound_on_error", true);
	obs_data_set_default_int(data, "sound_volume", 70);
	obs_data_set_default_int(data, "low_disk_warning_mb", 2048);
	obs_data_set_default_bool(data, "close_action_prompted", false);

	data_.enabled = obs_data_get_bool(data, "enabled");
	data_.auto_replay_buffer = obs_data_get_bool(data, "auto_replay_buffer");
	data_.replay_buffer_seconds = static_cast<uint32_t>(obs_data_get_int(data, "replay_buffer_seconds"));
	int grace = static_cast<int>(obs_data_get_int(data, "replay_grace_period_seconds"));
	if (grace < 0) {
		grace = 0;
	} else if (grace > 30) {
		grace = 30;
	}
	data_.replay_grace_period_seconds = static_cast<uint32_t>(grace);
	data_.manual_override_enabled = obs_data_get_bool(data, "manual_override_enabled");
	data_.auto_save_on_game_exit = obs_data_get_bool(data, "auto_save_on_game_exit");
	data_.clips_in_game_folders = obs_data_get_bool(data, "clips_in_game_folders");
	data_.library_limit_gb = static_cast<int>(obs_data_get_int(data, "library_limit_gb"));
	data_.name_clips_after_game = obs_data_get_bool(data, "name_clips_after_game");
	data_.short_clip_seconds = static_cast<int>(obs_data_get_int(data, "short_clip_seconds"));
	data_.user_games = obs_data_get_string(data, "user_games");
	data_.never_record_exes = obs_data_get_string(data, "never_record_exes");
	data_.migrated_obs_defaults_v1 = obs_data_get_bool(data, "migrated_obs_defaults_v1");
	data_.show_diagnostics_dock = obs_data_get_bool(data, "show_diagnostics_dock");
	data_.language = obs_data_get_string(data, "language");
	data_.game_discovery_enabled = obs_data_get_bool(data, "game_discovery_enabled");
	data_.classic_ui = obs_data_get_bool(data, "classic_ui");
	data_.preview_enabled = false; // Studio preview is session-only; ignore the legacy saved value.
	data_.studio_advanced_visible = obs_data_get_bool(data, "studio_advanced_visible");
	data_.first_run_completed = obs_data_get_bool(data, "first_run_completed");

	// Audio settings (M2-D)
	data_.mic_device_id = obs_data_get_string(data, "mic_device_id");
	data_.mic_enabled = obs_data_get_bool(data, "mic_enabled");
	data_.mic_volume = static_cast<float>(obs_data_get_double(data, "mic_volume"));
	data_.mic_hotkey_mode = obs_data_get_string(data, "mic_hotkey_mode");
	data_.mic_hotkey_key = obs_data_get_string(data, "mic_hotkey_key");
	data_.mic_voice_preset_enabled = obs_data_get_bool(data, "mic_voice_preset_enabled");
	data_.system_audio_enabled = obs_data_get_bool(data, "system_audio_enabled");
	data_.system_audio_volume = static_cast<float>(obs_data_get_double(data, "system_audio_volume"));
	data_.audio_track_mode = obs_data_get_string(data, "audio_track_mode");
	data_.recordings_path = obs_data_get_string(data, "recordings_path");
	data_.minimize_to_tray_on_close = obs_data_get_bool(data, "minimize_to_tray_on_close");
	data_.start_minimized_to_tray = obs_data_get_bool(data, "start_minimized_to_tray");
	data_.autostart_with_windows = obs_data_get_bool(data, "autostart_with_windows");
	data_.notifications_enabled = obs_data_get_bool(data, "notifications_enabled");
	data_.notify_on_replay_saved = obs_data_get_bool(data, "notify_on_replay_saved");
	data_.notify_on_errors = obs_data_get_bool(data, "notify_on_errors");
	data_.notify_on_low_disk = obs_data_get_bool(data, "notify_on_low_disk");
	data_.sound_on_save = obs_data_get_bool(data, "sound_on_save");
	data_.ingame_toast_enabled = obs_data_get_bool(data, "ingame_toast_enabled");
	data_.sound_on_error = obs_data_get_bool(data, "sound_on_error");
	data_.sound_volume = static_cast<int>(obs_data_get_int(data, "sound_volume"));
	data_.low_disk_warning_mb = static_cast<uint32_t>(obs_data_get_int(data, "low_disk_warning_mb"));
	data_.close_action_prompted = obs_data_get_bool(data, "close_action_prompted");
	data_.update_channel = obs_data_get_string(data, "update_channel");
	if (data_.update_channel.empty()) {
		data_.update_channel = "stable";
	}
	data_.custom_update_manifest_path = obs_data_get_string(data, "custom_update_manifest_path");
	data_.update_check_on_start = obs_data_get_bool(data, "update_check_on_start");
	data_.last_update_check_unix = obs_data_get_int(data, "last_update_check_unix");

	// Smart Clips (M4-B)
	data_.smart_clips_enabled = obs_data_get_bool(data, "smart_clips_enabled");
	data_.smart_clips_experimental_ack = obs_data_get_bool(data, "smart_clips_experimental_ack");
	data_.smart_clips_notice_pending = obs_data_get_bool(data, "smart_clips_notice_pending");
	// DEC-9 migration: enabled before the warning existed -> off until acknowledged.
	if (data_.smart_clips_enabled && !data_.smart_clips_experimental_ack) {
		data_.smart_clips_enabled = false;
		data_.smart_clips_notice_pending = true;
	}
	data_.smart_cs2_enabled = obs_data_has_user_value(data, "smart_cs2_enabled") ? obs_data_get_bool(data, "smart_cs2_enabled") : true;
	data_.smart_lol_enabled = obs_data_has_user_value(data, "smart_lol_enabled") ? obs_data_get_bool(data, "smart_lol_enabled") : true;
	data_.smart_dota2_enabled = obs_data_has_user_value(data, "smart_dota2_enabled") ? obs_data_get_bool(data, "smart_dota2_enabled") : true;
	data_.smart_clip_pre_roll_seconds = obs_data_has_user_value(data, "smart_clip_pre_roll_seconds")
		? static_cast<uint32_t>(obs_data_get_int(data, "smart_clip_pre_roll_seconds")) : 15;
	data_.smart_clip_post_roll_seconds = obs_data_has_user_value(data, "smart_clip_post_roll_seconds")
		? static_cast<uint32_t>(obs_data_get_int(data, "smart_clip_post_roll_seconds")) : 8;
	data_.smart_clip_cooldown_seconds = obs_data_has_user_value(data, "smart_clip_cooldown_seconds")
		? static_cast<uint32_t>(obs_data_get_int(data, "smart_clip_cooldown_seconds")) : 30;
	data_.smart_clip_merge_window_seconds = obs_data_has_user_value(data, "smart_clip_merge_window_seconds")
		? static_cast<uint32_t>(obs_data_get_int(data, "smart_clip_merge_window_seconds")) : 12;
	data_.smart_clip_max_per_session = obs_data_has_user_value(data, "smart_clip_max_per_session")
		? static_cast<uint32_t>(obs_data_get_int(data, "smart_clip_max_per_session")) : 20;
	data_.smart_clip_notifications = obs_data_has_user_value(data, "smart_clip_notifications")
		? obs_data_get_bool(data, "smart_clip_notifications") : true;
	data_.cs2_gsi_port = obs_data_has_user_value(data, "cs2_gsi_port")
		? static_cast<uint16_t>(obs_data_get_int(data, "cs2_gsi_port")) : 31337;
	data_.cs2_gsi_auth_token = obs_data_get_string(data, "cs2_gsi_auth_token");

	// Hotkeys (M3-B)
	obs_data_t *hotkeys_data = obs_data_get_obj(data, "hotkeys");
	if (hotkeys_data) {
		obs_data_item_t *item = obs_data_first(hotkeys_data);
		while (item) {
			const char *name = obs_data_item_get_name(item);
			const char *val = obs_data_item_get_string(item);
			if (name && val) {
				data_.hotkeys[name] = val;
			}
			obs_data_item_next(&item);
		}
		obs_data_release(hotkeys_data);
	}

	obs_data_release(data);
	Logger::info("Configuration successfully loaded from: " + config_path_);
	return true;
}

ConfigData Config::snapshot() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return data_;
}

void Config::update(const std::function<void(ConfigData &)> &mutator)
{
	uint64_t generation = 0;
	{
		std::lock_guard<std::recursive_mutex> lock(mutex_);
		if (mutator) {
			mutator(data_);
		}
		dirty_.store(true);
		generation = ++update_generation_;
	}
	// Debounce: only the timer of the latest update writes the file.
	core::post_to_main_delayed(kSaveDebounceMs, [this, generation]() { on_debounced_save(generation); });
}

void Config::on_debounced_save(uint64_t generation)
{
	if (generation != update_generation_.load() || !dirty_.load()) {
		return; // superseded by a newer update, or already flushed
	}
	flush();
}

bool Config::flush()
{
	if (!dirty_.exchange(false)) {
		return true;
	}
	return save();
}

bool Config::save() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (config_path_.empty()) {
		if (!obs_current_module()) {
			const_cast<Config *>(this)->config_path_ = to_utf8((std::filesystem::temp_directory_path() / "playtape_test_config.json"));
		} else {
			char *path = obs_module_config_path("config.json");
			if (!path) {
				Logger::error("Failed to acquire config path for saving.");
				return false;
			}
			const_cast<Config *>(this)->config_path_ = path;
			bfree(path);
		}
	}

	// Ensure destination directory exists
	size_t last_slash = config_path_.find_last_of("/\\");
	if (last_slash != std::string::npos) {
		std::string dir = config_path_.substr(0, last_slash);
		os_mkdirs(dir.c_str());
	}

	obs_data_t *data = obs_data_create();
	obs_data_set_bool(data, "enabled", data_.enabled);
	obs_data_set_bool(data, "auto_replay_buffer", data_.auto_replay_buffer);
	obs_data_set_int(data, "replay_buffer_seconds", data_.replay_buffer_seconds);
	obs_data_set_int(data, "replay_grace_period_seconds", data_.replay_grace_period_seconds);
	obs_data_set_bool(data, "manual_override_enabled", data_.manual_override_enabled);
	obs_data_set_bool(data, "auto_save_on_game_exit", data_.auto_save_on_game_exit);
	obs_data_set_bool(data, "clips_in_game_folders", data_.clips_in_game_folders);
	obs_data_set_int(data, "library_limit_gb", data_.library_limit_gb);
	obs_data_set_bool(data, "name_clips_after_game", data_.name_clips_after_game);
	obs_data_set_int(data, "short_clip_seconds", data_.short_clip_seconds);
	obs_data_set_string(data, "user_games", data_.user_games.c_str());
	obs_data_set_string(data, "never_record_exes", data_.never_record_exes.c_str());
	obs_data_set_bool(data, "migrated_obs_defaults_v1", data_.migrated_obs_defaults_v1);
	obs_data_set_bool(data, "show_diagnostics_dock", data_.show_diagnostics_dock);
	obs_data_set_string(data, "language", data_.language.c_str());
	obs_data_set_bool(data, "game_discovery_enabled", data_.game_discovery_enabled);
	obs_data_set_bool(data, "classic_ui", data_.classic_ui);
	obs_data_set_bool(data, "studio_advanced_visible", data_.studio_advanced_visible);
	obs_data_set_bool(data, "first_run_completed", data_.first_run_completed);

	// Audio settings (M2-D)
	obs_data_set_string(data, "mic_device_id", data_.mic_device_id.c_str());
	obs_data_set_bool(data, "mic_enabled", data_.mic_enabled);
	obs_data_set_double(data, "mic_volume", data_.mic_volume);
	obs_data_set_string(data, "mic_hotkey_mode", data_.mic_hotkey_mode.c_str());
	obs_data_set_string(data, "mic_hotkey_key", data_.mic_hotkey_key.c_str());
	obs_data_set_bool(data, "mic_voice_preset_enabled", data_.mic_voice_preset_enabled);
	obs_data_set_bool(data, "system_audio_enabled", data_.system_audio_enabled);
	obs_data_set_double(data, "system_audio_volume", data_.system_audio_volume);
	obs_data_set_string(data, "audio_track_mode", data_.audio_track_mode.c_str());
	obs_data_set_string(data, "recordings_path", data_.recordings_path.c_str());
	obs_data_set_bool(data, "minimize_to_tray_on_close", data_.minimize_to_tray_on_close);
	obs_data_set_bool(data, "start_minimized_to_tray", data_.start_minimized_to_tray);
	obs_data_set_bool(data, "autostart_with_windows", data_.autostart_with_windows);
	obs_data_set_bool(data, "notifications_enabled", data_.notifications_enabled);
	obs_data_set_bool(data, "notify_on_replay_saved", data_.notify_on_replay_saved);
	obs_data_set_bool(data, "notify_on_errors", data_.notify_on_errors);
	obs_data_set_bool(data, "notify_on_low_disk", data_.notify_on_low_disk);
	obs_data_set_bool(data, "sound_on_save", data_.sound_on_save);
	obs_data_set_bool(data, "ingame_toast_enabled", data_.ingame_toast_enabled);
	obs_data_set_bool(data, "sound_on_error", data_.sound_on_error);
	obs_data_set_int(data, "sound_volume", data_.sound_volume);
	obs_data_set_int(data, "low_disk_warning_mb", data_.low_disk_warning_mb);
	obs_data_set_bool(data, "close_action_prompted", data_.close_action_prompted);
	obs_data_set_string(data, "update_channel", data_.update_channel.c_str());
	obs_data_set_string(data, "custom_update_manifest_path", data_.custom_update_manifest_path.c_str());
	obs_data_set_bool(data, "update_check_on_start", data_.update_check_on_start);
	obs_data_set_int(data, "last_update_check_unix", data_.last_update_check_unix);

	// Smart Clips (M4-B)
	obs_data_set_bool(data, "smart_clips_enabled", data_.smart_clips_enabled);
	obs_data_set_bool(data, "smart_clips_experimental_ack", data_.smart_clips_experimental_ack);
	obs_data_set_bool(data, "smart_clips_notice_pending", data_.smart_clips_notice_pending);
	obs_data_set_bool(data, "smart_cs2_enabled", data_.smart_cs2_enabled);
	obs_data_set_bool(data, "smart_lol_enabled", data_.smart_lol_enabled);
	obs_data_set_bool(data, "smart_dota2_enabled", data_.smart_dota2_enabled);
	obs_data_set_int(data, "smart_clip_pre_roll_seconds", data_.smart_clip_pre_roll_seconds);
	obs_data_set_int(data, "smart_clip_post_roll_seconds", data_.smart_clip_post_roll_seconds);
	obs_data_set_int(data, "smart_clip_cooldown_seconds", data_.smart_clip_cooldown_seconds);
	obs_data_set_int(data, "smart_clip_merge_window_seconds", data_.smart_clip_merge_window_seconds);
	obs_data_set_int(data, "smart_clip_max_per_session", data_.smart_clip_max_per_session);
	obs_data_set_bool(data, "smart_clip_notifications", data_.smart_clip_notifications);
	obs_data_set_int(data, "cs2_gsi_port", data_.cs2_gsi_port);
	obs_data_set_string(data, "cs2_gsi_auth_token", data_.cs2_gsi_auth_token.c_str());

	// Hotkeys (M3-B)
	obs_data_t *hotkeys_data = obs_data_create();
	for (const auto &[k, v] : data_.hotkeys) {
		obs_data_set_string(hotkeys_data, k.c_str(), v.c_str());
	}
	obs_data_set_obj(data, "hotkeys", hotkeys_data);
	obs_data_release(hotkeys_data);

	bool success = obs_data_save_json_safe(data, config_path_.c_str(), "tmp", "bak");
	obs_data_release(data);

	if (success) {
		++save_count_;
		Logger::debug("Configuration saved successfully.");
	} else {
		Logger::warning("Failed to save configuration to: " + config_path_);
	}

	return success;
}

} // namespace playtape
