#include "config.hpp"
#include "logger.hpp"

#include <obs-module.h>
#include <obs-data.h>
#include <util/bmem.h>
#include <util/platform.h>
#include <filesystem>

namespace playtape {

Config &Config::instance()
{
	static Config s_instance;
	return s_instance;
}

bool Config::load()
{
	if (!obs_current_module()) {
		if (config_path_.empty()) {
			config_path_ = (std::filesystem::temp_directory_path() / "playtape_test_config.json").string();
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
	obs_data_set_default_bool(data, "auto_replay_buffer", false);
	obs_data_set_default_int(data, "replay_buffer_seconds", 60);
	obs_data_set_default_int(data, "replay_grace_period_seconds", 0);
	obs_data_set_default_bool(data, "manual_override_enabled", true);
	obs_data_set_default_bool(data, "auto_save_on_game_exit", false);
	obs_data_set_default_bool(data, "show_diagnostics_dock", true);
	obs_data_set_default_string(data, "language", "auto");
	obs_data_set_default_bool(data, "game_discovery_enabled", true);
	obs_data_set_default_bool(data, "classic_ui", false);
	obs_data_set_default_bool(data, "preview_enabled", true);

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
	data_.show_diagnostics_dock = obs_data_get_bool(data, "show_diagnostics_dock");
	data_.language = obs_data_get_string(data, "language");
	data_.game_discovery_enabled = obs_data_get_bool(data, "game_discovery_enabled");
	data_.classic_ui = obs_data_get_bool(data, "classic_ui");
	data_.preview_enabled = obs_data_get_bool(data, "preview_enabled");

	obs_data_release(data);
	Logger::info("Configuration successfully loaded from: " + config_path_);
	return true;
}

bool Config::save() const
{
	if (config_path_.empty()) {
		if (!obs_current_module()) {
			const_cast<Config *>(this)->config_path_ = (std::filesystem::temp_directory_path() / "playtape_test_config.json").string();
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
	obs_data_set_bool(data, "show_diagnostics_dock", data_.show_diagnostics_dock);
	obs_data_set_string(data, "language", data_.language.c_str());
	obs_data_set_bool(data, "game_discovery_enabled", data_.game_discovery_enabled);
	obs_data_set_bool(data, "classic_ui", data_.classic_ui);
	obs_data_set_bool(data, "preview_enabled", data_.preview_enabled);

	bool success = obs_data_save_json_safe(data, config_path_.c_str(), "tmp", "bak");
	obs_data_release(data);

	if (success) {
		Logger::debug("Configuration saved successfully.");
	} else {
		Logger::warning("Failed to save configuration to: " + config_path_);
	}

	return success;
}

} // namespace playtape
