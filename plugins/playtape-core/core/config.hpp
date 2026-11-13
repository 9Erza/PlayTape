#pragma once

#include <string>
#include <cstdint>
#include <unordered_map>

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

	// Audio settings (M2-D)
	std::string mic_device_id = "default";
	bool mic_enabled = false;                   // Default FALSE for privacy
	float mic_volume = 1.0f;
	std::string mic_hotkey_mode = "toggle";     // "toggle", "ptt", "ptm", "none"
	std::string mic_hotkey_key = "F11";
	bool mic_voice_preset_enabled = false;
	std::string system_audio_enabled_legacy;
	bool system_audio_enabled = false;          // Default FALSE for privacy
	float system_audio_volume = 1.0f;
	std::string audio_track_mode = "standard";  // "standard" or "multitrack"

	// Recordings storage path (M3-D)
	std::string recordings_path;

	// Background Runtime & System Tray (M3-E)
	bool minimize_to_tray_on_close = true;       // X button minimizes to tray (default true)
	bool start_minimized_to_tray = false;        // Launch minimized directly to tray
	bool autostart_with_windows = false;         // Start with Windows login (default false)
	bool notifications_enabled = true;           // System tray notifications enabled
	bool notify_on_replay_saved = true;          // Balloon notification when replay saved
	bool notify_on_errors = true;                // Balloon notification on errors
	bool notify_on_low_disk = true;              // Warning when recording drive is low on space
	uint32_t low_disk_warning_mb = 2048;         // Threshold in MB (default 2 GB)
	bool close_action_prompted = false;          // Has user been informed about X button behavior?

	// Safe Updates & Production Diagnostics (M4-A)
	std::string update_channel = "stable";
	std::string custom_update_manifest_path;

	// Configurable Global Hotkeys (M3-B)
	std::unordered_map<std::string, std::string> hotkeys;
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
