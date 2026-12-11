#pragma once

#include <string>
#include <cstdint>
#include <unordered_map>
#include <atomic>
#include <functional>
#include <mutex>

namespace playtape {

struct ConfigData {
	bool enabled = true;
	bool auto_replay_buffer = true;
	uint32_t replay_buffer_seconds = 60;
	uint32_t replay_grace_period_seconds = 5;
	bool manual_override_enabled = true;
	bool auto_save_on_game_exit = false;
	bool clips_in_game_folders = false; // L-02b: save clips to "<recordings>/<game>/"
	int library_limit_gb = 0;           // UX-07b: 0 = no limit; over it, oldest non-favorites go to the Recycle Bin
	bool name_clips_after_game = true; // L-02: "<game> YYYY-MM-DD HH-mm-ss.mp4" instead of "Replay ..."
	int short_clip_seconds = 30;       // UX-07a: length kept by the "short clip" hotkey
	std::string user_games;            // D-01a: "exe\tName" lines marked as games by the user
	std::string never_record_exes;     // D-01a: exe names the user never wants recorded
	bool migrated_obs_defaults_v1 = false; // R-05: one-time OBS profile normalization done
	bool show_diagnostics_dock = true;
	std::string language = "auto";
	bool game_discovery_enabled = true;
	bool classic_ui = false;
	bool preview_enabled = false;
	bool studio_advanced_visible = false; // A-04: Studio hidden by default (advanced mode)
	bool first_run_completed = false;     // UX-02: first-run wizard shown (finished or skipped)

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
	bool ingame_toast_enabled = true;            // UX-12: "clip saved" toast over the game (no focus)
	bool sound_on_save = true;                   // UX-01: play confirmation sound after a clip is saved
	bool sound_on_error = true;                  // UX-01: play error sound when saving fails
	int sound_volume = 70;                       // UX-01: 0-100
	bool close_action_prompted = false;          // Has user been informed about X button behavior?

	// Safe Updates & Production Diagnostics (M4-A)
	std::string update_channel = "stable";
	std::string custom_update_manifest_path;
	bool update_check_on_start = false;   // REL-04 / DEC-6: opt-in, notification only
	int64_t last_update_check_unix = 0;

	// Smart Clips & Automatic Highlights (M4-B)
	bool smart_clips_experimental_ack = false;   // DEC-9: user accepted the experimental warning
	bool smart_clips_notice_pending = false;     // DEC-9: tell once that Smart Clips were turned off
	bool smart_clips_enabled = false;            // Default false (strictly opt-in)
	bool smart_cs2_enabled = true;                // CS2 GSI enabled when Smart Clips active
	bool smart_lol_enabled = true;                // LoL API enabled when Smart Clips active
	bool smart_dota2_enabled = true;              // SC-08: Dota 2 GSI (same local server/token as CS2)
	uint32_t smart_clip_pre_roll_seconds = 15;    // Pre-event buffer (default 15s)
	uint32_t smart_clip_post_roll_seconds = 8;    // Post-event buffer (default 8s)
	uint32_t smart_clip_cooldown_seconds = 30;    // Cooldown between triggers of same rule (default 30s)
	uint32_t smart_clip_merge_window_seconds = 12;// Merge window for overlapping events (default 12s)
	uint32_t smart_clip_max_per_session = 20;     // Max automatic clips per session
	bool smart_clip_notifications = true;         // Notify on smart clip saved
	uint16_t cs2_gsi_port = 31337;                // Local HTTP port for CS2 GSI (127.0.0.1 only)
	std::string cs2_gsi_auth_token;               // Generated or stored secret auth token

	// Configurable Global Hotkeys (M3-B)
	std::unordered_map<std::string, std::string> hotkeys;

	// DEC-9: without the acknowledgement Smart Clips count as off everywhere.
	bool smart_clips_active() const { return smart_clips_experimental_ack && smart_clips_enabled; }
};

class Config {
public:
	static Config &instance();

	bool load();
	bool save() const;

	// Legacy direct access (main thread only). Prefer snapshot()/update() in new code (A-02).
	const ConfigData &data() const { return data_; }
	ConfigData &data() { return data_; }

	// A-02: thread-safe copy of the current settings.
	ConfigData snapshot() const;
	// A-02: modify settings under the lock and schedule one debounced save on the main thread.
	void update(const std::function<void(ConfigData &)> &mutator);
	// Writes a pending debounced save now (e.g. on shutdown). Returns false if the save failed.
	bool flush();
	bool has_pending_save() const { return dirty_.load(); }
	uint64_t save_count() const { return save_count_.load(); }

	static constexpr int kSaveDebounceMs = 300;

	const std::string &config_path() const { return config_path_; }

private:
	Config() = default;
	~Config() = default;

	void on_debounced_save(uint64_t generation);

	mutable std::recursive_mutex mutex_;
	ConfigData data_;
	std::string config_path_;
	std::atomic<bool> dirty_{false};
	std::atomic<uint64_t> update_generation_{0};
	mutable std::atomic<uint64_t> save_count_{0};
};

} // namespace playtape
