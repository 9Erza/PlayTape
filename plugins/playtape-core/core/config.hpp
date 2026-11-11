#pragma once

#include <string>
#include <cstdint>

namespace playtape {

struct ConfigData {
	bool enabled = true;
	bool auto_replay_buffer = true;
	uint32_t replay_buffer_seconds = 120;
	bool show_diagnostics_dock = true;
	std::string language = "auto";
	bool game_discovery_enabled = true;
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
