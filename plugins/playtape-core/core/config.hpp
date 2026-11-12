#pragma once

#include <string>
#include <cstdint>

namespace playtape {

struct ConfigData {
	bool enabled = true;
	bool auto_replay_buffer = false;
	uint32_t replay_buffer_seconds = 60;
	uint32_t replay_grace_period_seconds = 0;
	bool manual_override_enabled = true;
	bool auto_save_on_game_exit = false;
	bool show_diagnostics_dock = true;
	std::string language = "auto";
	bool game_discovery_enabled = true;
	bool classic_ui = false;
	bool preview_enabled = true;
};

class Config {
public:
	static Config &instance();

	bool load();
	bool save() const;

	const ConfigData &data() const { return data_; }
	ConfigData &data() { return data_; }

	const std::string &config_path() const { return config_path_; }

private:
	Config() = default;
	~Config() = default;

	ConfigData data_;
	std::string config_path_;
};

} // namespace playtape
