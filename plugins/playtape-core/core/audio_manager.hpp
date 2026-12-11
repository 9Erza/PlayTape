#pragma once

#include "game_identity.hpp"
#include "game_profile.hpp"

#include <obs.h>
#include <obs-audio-controls.h>

#include <string>
#include <vector>
#include <mutex>
#include <atomic>
#include <memory>

namespace playtape::core {

enum class MicHotkeyMode {
	None = 0,
	ToggleMute = 1,
	PushToTalk = 2,
	PushToMute = 3
};

inline const char *mic_hotkey_mode_to_string(MicHotkeyMode mode)
{
	switch (mode) {
	case MicHotkeyMode::None:
		return "none";
	case MicHotkeyMode::ToggleMute:
		return "toggle";
	case MicHotkeyMode::PushToTalk:
		return "ptt";
	case MicHotkeyMode::PushToMute:
		return "ptm";
	default:
		return "toggle";
	}
}

inline MicHotkeyMode mic_hotkey_mode_from_string(const std::string &str)
{
	if (str == "none") return MicHotkeyMode::None;
	if (str == "ptt") return MicHotkeyMode::PushToTalk;
	if (str == "ptm") return MicHotkeyMode::PushToMute;
	return MicHotkeyMode::ToggleMute;
}

enum class AudioTrackMode {
	Standard = 0, // Single stereo mix (Track 1)
	MultiTrack = 1 // Multi-track: Track 1 = Mix, Track 2 = Game, Track 3 = Mic
};

inline const char *audio_track_mode_to_string(AudioTrackMode mode)
{
	return mode == AudioTrackMode::MultiTrack ? "multitrack" : "standard";
}

inline AudioTrackMode audio_track_mode_from_string(const std::string &str)
{
	return str == "multitrack" ? AudioTrackMode::MultiTrack : AudioTrackMode::Standard;
}

struct AudioChannelLevels {
	float magnitude = -60.0f; // dB (-60 to 0)
	float peak = -60.0f;      // dB (-60 to 0)
	float input_peak = -60.0f;
	bool clipping = false;
};

struct AudioDeviceInfo {
	std::string id;
	std::string name;
};

// Threading (R-04): call public methods from the Qt main thread only; see core/main_thread.hpp.
class AudioManager {
public:
	static AudioManager &instance();

	bool initialize();
	void shutdown();
	bool is_initialized() const { return initialized_; }

	void ensure_sources();
	void release_sources();

	void set_test_mode(bool test_mode) { test_mode_ = test_mode; }
	bool is_test_mode() const { return test_mode_; }

	// --- Game Audio Management (channel 11) ---
	bool update_game_audio(const GameIdentity &identity, const GameProfile &profile);
	void clear_game_audio();
	void set_game_audio_volume(float volume); // 0.0f - 1.0f (or higher)
	float get_game_audio_volume() const;
	void set_game_audio_muted(bool muted);
	bool is_game_audio_muted() const;
	std::string get_game_audio_status_text() const;
	AudioChannelLevels get_game_audio_levels() const;

	// --- Microphone Management (channel 12) ---
	std::vector<AudioDeviceInfo> get_available_microphones() const;
	bool set_mic_device(const std::string &device_id);
	std::string get_mic_device_id() const { return current_mic_device_id_; }
	void set_mic_enabled(bool enabled);
	bool is_mic_enabled() const;
	void set_mic_volume(float volume);
	float get_mic_volume() const;
	void set_mic_muted(bool muted);
	bool is_mic_muted() const;
	std::string get_mic_status_text() const;
	AudioChannelLevels get_mic_levels() const;
	bool is_mic_device_connected() const;

	// --- Microphone Hotkey Controls ---
	void set_mic_hotkey_mode(MicHotkeyMode mode);
	MicHotkeyMode get_mic_hotkey_mode() const { return mic_hotkey_mode_; }
	void handle_mic_hotkey_event(bool pressed);

	// --- Microphone Filters & Voice Preset ---
	bool apply_voice_preset(bool enable);
	bool is_voice_preset_enabled() const { return voice_preset_enabled_; }
	bool set_filter_enabled(const std::string &filter_id, bool enabled);
	bool is_filter_enabled(const std::string &filter_id) const;

	// --- System / Desktop Audio (channel 10, disabled by default) ---
	void set_system_audio_enabled(bool enabled);
	bool is_system_audio_enabled() const;
	void set_system_audio_volume(float volume);
	float get_system_audio_volume() const;
	void set_system_audio_muted(bool muted);
	bool is_system_audio_muted() const;
	std::string get_system_audio_status_text() const;
	AudioChannelLevels get_system_audio_levels() const;

	// --- Output Tracks Configuration ---
	void set_audio_track_mode(AudioTrackMode mode);
	AudioTrackMode get_audio_track_mode() const { return track_mode_; }

	// Volmeter callbacks (static C callbacks for libobs)
	static void game_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
	                            const float peak[MAX_AUDIO_CHANNELS],
	                            const float inputPeak[MAX_AUDIO_CHANNELS]);
	static void mic_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
	                           const float peak[MAX_AUDIO_CHANNELS],
	                           const float inputPeak[MAX_AUDIO_CHANNELS]);
	static void system_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
	                              const float peak[MAX_AUDIO_CHANNELS],
	                              const float inputPeak[MAX_AUDIO_CHANNELS]);

	// Testing helpers
	void inject_levels(int channel_idx, float mag, float pk, bool clip);

private:
	AudioManager() = default;
	~AudioManager() = default;

	AudioManager(const AudioManager &) = delete;
	AudioManager &operator=(const AudioManager &) = delete;

	void update_channel_levels(AudioChannelLevels &target,
	                           const float magnitude[MAX_AUDIO_CHANNELS],
	                           const float peak[MAX_AUDIO_CHANNELS]);

	// True when real OBS sources can be used (not in test mode, OBS running).
	bool native_ready() const { return !test_mode_ && obs_initialized(); }

	void apply_voice_preset_locked(bool enable);
	void apply_audio_mixers_routing_locked();
	// Returns how many legacy sources were removed.
	int migrate_legacy_channels_locked();

	// Native sources: each creates the source and its volmeter once and wires it to its OBS channel.
	bool ensure_system_source_locked();
	bool ensure_game_source_locked();
	bool ensure_mic_source_locked();
	void configure_system_channel_locked();
	void disable_system_channel_locked();
	void release_volmeters_locked();
	void release_sources_locked();
	void unregister_hotkeys_locked();
	void register_hotkeys_locked();
	void load_config_locked();

	void apply_game_profile_locked(const GameIdentity &identity, const GameProfile &profile);
	void apply_mic_override(const GameProfile &profile);
	void apply_mic_muted_locked(bool muted);

	// Stores one volmeter reading in the member that `levels` points to.
	static void store_levels(void *param, AudioChannelLevels AudioManager::*levels,
				 const float magnitude[MAX_AUDIO_CHANNELS], const float peak[MAX_AUDIO_CHANNELS]);

	mutable std::recursive_mutex mutex_;
	bool initialized_ = false;
	bool sources_created_ = false;
	bool test_mode_ = false;

	// OBS Sources
	obs_source_t *game_audio_source_ = nullptr; // wasapi_process_output_capture on channel 11
	obs_source_t *mic_source_ = nullptr;        // wasapi_input_capture on channel 12
	obs_source_t *system_source_ = nullptr;     // wasapi_output_capture on channel 10

	// OBS Volmeters
	obs_volmeter_t *game_volmeter_ = nullptr;
	obs_volmeter_t *mic_volmeter_ = nullptr;
	obs_volmeter_t *system_volmeter_ = nullptr;

	// Cached Levels (protected by levels_mutex_)
	mutable std::mutex levels_mutex_;
	AudioChannelLevels game_levels_;
	AudioChannelLevels mic_levels_;
	AudioChannelLevels system_levels_;

	// State fields
	std::string current_game_exe_;
	std::string current_game_title_;
	std::string current_mic_device_id_ = "default";
	bool mic_enabled_ = false;       // Default FALSE for privacy
	float mic_volume_ = 1.0f;
	float game_audio_volume_ = 1.0f; // last requested game volume (source may not exist yet / test mode)
	bool game_audio_muted_ = false;
	bool mic_muted_ = true;          // Default MUTED for privacy
	MicHotkeyMode mic_hotkey_mode_ = MicHotkeyMode::ToggleMute;
	bool ptt_pressed_ = false;
	bool voice_preset_enabled_ = false;

	bool system_audio_enabled_ = false; // Default FALSE for privacy
	float system_audio_volume_ = 1.0f;
	bool system_audio_muted_ = false;

	AudioTrackMode track_mode_ = AudioTrackMode::Standard;
	obs_hotkey_id hotkey_toggle_mute_ = OBS_INVALID_HOTKEY_ID;
	obs_hotkey_id hotkey_ptt_ = OBS_INVALID_HOTKEY_ID;
};

} // namespace playtape::core
