#include "audio_manager.hpp"
#include "core_text.hpp"
#include "window_string.hpp"
#include "logger.hpp"
#include "config.hpp"

#include <obs-frontend-api.h>

#include "playtape/logic/audio_channels.hpp"

#include <algorithm>
#include <optional>

namespace playtape::core {

namespace {

std::string format_audio_window_string(const GameIdentity &identity)
{
	return format_obs_window_string(identity.window_title, identity.window_class, identity.exe_name); // C-02
}

bool is_push_mode(MicHotkeyMode mode)
{
	return mode == MicHotkeyMode::PushToTalk || mode == MicHotkeyMode::PushToMute;
}

void hotkey_toggle_mute_callback(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	if (!pressed) return;
	auto *mgr = static_cast<AudioManager *>(data);
	if (mgr && mgr->get_mic_hotkey_mode() == MicHotkeyMode::ToggleMute) {
		mgr->handle_mic_hotkey_event(true);
	}
}

void hotkey_ptt_callback(void *data, obs_hotkey_id, obs_hotkey_t *, bool pressed)
{
	auto *mgr = static_cast<AudioManager *>(data);
	if (mgr && is_push_mode(mgr->get_mic_hotkey_mode())) {
		mgr->handle_mic_hotkey_event(pressed);
	}
}

std::string default_device_label()
{
	return core_text("PlayTape.AudioStatus.DefaultDevice", "Domyślne urządzenie Windows");
}

// The WASAPI input devices OBS knows about (id + display name).
std::vector<AudioDeviceInfo> list_obs_microphones()
{
	std::vector<AudioDeviceInfo> devices;
	obs_properties_t *props = obs_get_source_properties("wasapi_input_capture");
	if (!props) {
		return devices;
	}
	obs_property_t *prop = obs_properties_get(props, "device_id");
	const size_t count = prop ? obs_property_list_item_count(prop) : 0;
	for (size_t i = 0; i < count; ++i) {
		const char *name = obs_property_list_item_name(prop, i);
		const char *val = obs_property_list_item_string(prop, i);
		if (name && val) {
			devices.push_back({val, name});
		}
	}
	obs_properties_destroy(props);
	return devices;
}

void set_source_window(obs_source_t *source, const char *window)
{
	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "window", window);
	obs_data_set_int(settings, "priority", 2); // WINDOW_PRIORITY_EXE
	obs_source_update(source, settings);
	obs_data_release(settings);
}

} // namespace

AudioManager &AudioManager::instance()
{
	static AudioManager s_instance;
	return s_instance;
}

void AudioManager::load_config_locked()
{
	const auto &cfg = Config::instance().data();
	current_mic_device_id_ = cfg.mic_device_id.empty() ? "default" : cfg.mic_device_id;
	mic_enabled_ = cfg.mic_enabled; // Default FALSE for privacy
	mic_volume_ = cfg.mic_volume;
	mic_muted_ = !mic_enabled_;     // Default MUTED for privacy
	mic_hotkey_mode_ = mic_hotkey_mode_from_string(cfg.mic_hotkey_mode);
	voice_preset_enabled_ = cfg.mic_voice_preset_enabled;

	system_audio_enabled_ = cfg.system_audio_enabled; // Default FALSE for privacy
	system_audio_volume_ = cfg.system_audio_volume;
	system_audio_muted_ = false;

	track_mode_ = audio_track_mode_from_string(cfg.audio_track_mode);
}

// Global hotkeys through the native OBS hotkey engine.
void AudioManager::register_hotkeys_locked()
{
	hotkey_toggle_mute_ = obs_hotkey_register_frontend("PlayTape.ToggleMicMute",
							   "PlayTape: Przełącz wyciszenie mikrofonu",
							   hotkey_toggle_mute_callback, this);
	hotkey_ptt_ = obs_hotkey_register_frontend("PlayTape.PushToTalk",
						   "PlayTape: Naciśnij, aby mówić (Push-to-Talk)",
						   hotkey_ptt_callback, this);
}

bool AudioManager::initialize()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (initialized_) {
		return true;
	}

	Logger::info("Initializing AudioManager...");
	load_config_locked();
	if (!test_mode_ && obs_initialized()) {
		register_hotkeys_locked();
	}
	initialized_ = true;
	Logger::info("AudioManager initialized successfully.");
	return true;
}

// --- Game Audio Management ---

void AudioManager::apply_game_profile_locked(const GameIdentity &identity, const GameProfile &profile)
{
	const std::string win_str = format_audio_window_string(identity);
	set_source_window(game_audio_source_, win_str.c_str());
	obs_source_set_volume(game_audio_source_, profile.game_audio_volume);
	obs_source_set_muted(game_audio_source_, profile.game_audio_muted);

	Logger::info("Mapped Game Audio to window '" + win_str + "' (Vol=" +
		     std::to_string(static_cast<int>(profile.game_audio_volume * 100)) + "%).");
}

// Per-game microphone override from the game profile.
void AudioManager::apply_mic_override(const GameProfile &profile)
{
	if (!profile.mic_enabled_override) {
		return;
	}
	set_mic_enabled(profile.mic_enabled);
	if (profile.mic_volume_override >= 0.0f) {
		set_mic_volume(profile.mic_volume_override);
	}
}

bool AudioManager::update_game_audio(const GameIdentity &identity, const GameProfile &profile)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	current_game_exe_ = identity.exe_name;
	current_game_title_ = profile.game_name.empty() ? identity.exe_name : profile.game_name;
	game_audio_volume_ = std::clamp(profile.game_audio_volume, 0.0f, 2.0f);
	game_audio_muted_ = profile.game_audio_muted;

	if (test_mode_ || !obs_initialized()) {
		return true;
	}
	if (ensure_game_source_locked()) {
		apply_game_profile_locked(identity, profile);
	}
	apply_mic_override(profile);
	return true;
}

void AudioManager::clear_game_audio()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	current_game_exe_.clear();
	current_game_title_.clear();

	if (!test_mode_ && game_audio_source_) {
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "window", "");
		obs_source_update(game_audio_source_, settings);
		obs_data_release(settings);
	}
}

void AudioManager::set_game_audio_volume(float volume)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	volume = std::clamp(volume, 0.0f, 2.0f);
	game_audio_volume_ = volume;
	if (!test_mode_ && game_audio_source_) {
		obs_source_set_volume(game_audio_source_, volume);
	}
}

float AudioManager::get_game_audio_volume() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && game_audio_source_) {
		return obs_source_get_volume(game_audio_source_);
	}
	return game_audio_volume_;
}

void AudioManager::set_game_audio_muted(bool muted)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	game_audio_muted_ = muted;
	if (!test_mode_ && game_audio_source_) {
		obs_source_set_muted(game_audio_source_, muted);
	}
}

bool AudioManager::is_game_audio_muted() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && game_audio_source_) {
		return obs_source_muted(game_audio_source_);
	}
	return game_audio_muted_;
}

std::string AudioManager::get_game_audio_status_text() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (is_game_audio_muted()) {
		return "Wyciszony";
	}
	if (!current_game_exe_.empty()) {
		return "Aktywne: " + current_game_exe_;
	}
	return core_text("PlayTape.AudioStatus.WaitingForGame", "Oczekiwanie na grę");
}

AudioChannelLevels AudioManager::get_game_audio_levels() const
{
	std::lock_guard<std::mutex> lock(levels_mutex_);
	return game_levels_;
}

// --- Microphone Management ---

std::vector<AudioDeviceInfo> AudioManager::get_available_microphones() const
{
	if (test_mode_ || !obs_initialized()) {
		return {{"default", default_device_label()}, {"mic1", "Mikrofon Realtek(R) Audio"}};
	}
	std::vector<AudioDeviceInfo> devices = list_obs_microphones();
	if (devices.empty()) {
		devices.push_back({"default", default_device_label()});
	}
	return devices;
}

bool AudioManager::set_mic_device(const std::string &device_id)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	current_mic_device_id_ = device_id.empty() ? "default" : device_id;
	Config::instance().data().mic_device_id = current_mic_device_id_;

	if (test_mode_ || !obs_initialized()) {
		return true;
	}
	if (!mic_source_) {
		return ensure_mic_source_locked();
	}

	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "device_id", current_mic_device_id_.c_str());
	obs_source_update(mic_source_, settings);
	obs_data_release(settings);

	Logger::info("Microphone device updated to '" + current_mic_device_id_ + "'.");
	return true;
}

bool AudioManager::is_mic_device_connected() const
{
	if (current_mic_device_id_ == "default") {
		return true;
	}
	const auto devices = get_available_microphones();
	return std::any_of(devices.begin(), devices.end(),
			   [this](const AudioDeviceInfo &dev) { return dev.id == current_mic_device_id_; });
}

void AudioManager::set_mic_enabled(bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	mic_enabled_ = enabled;
	Config::instance().data().mic_enabled = enabled;

	if (test_mode_ || !obs_initialized()) {
		mic_muted_ = !enabled;
		return;
	}
	if (enabled) {
		ensure_mic_source_locked();
	}
	if (mic_source_) {
		obs_source_set_muted(mic_source_, !enabled);
	}
	mic_muted_ = !enabled;
	Logger::info("Microphone " + std::string(enabled ? "ENABLED" : "DISABLED (MUTED)"));
}

bool AudioManager::is_mic_enabled() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return mic_enabled_;
}

void AudioManager::set_mic_volume(float volume)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	mic_volume_ = std::clamp(volume, 0.0f, 2.0f);
	Config::instance().data().mic_volume = mic_volume_;

	if (!test_mode_ && mic_source_) {
		obs_source_set_volume(mic_source_, mic_volume_);
	}
}

float AudioManager::get_mic_volume() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && mic_source_) {
		return obs_source_get_volume(mic_source_);
	}
	return mic_volume_;
}

void AudioManager::set_mic_muted(bool muted)
{
	set_mic_enabled(!muted);
}

bool AudioManager::is_mic_muted() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && mic_source_) {
		return obs_source_muted(mic_source_);
	}
	return mic_muted_;
}

std::string AudioManager::get_mic_status_text() const
{
	if (!is_mic_device_connected()) {
		return core_text("PlayTape.AudioStatus.Disconnected", "Urządzenie odłączone");
	}
	if (!is_mic_enabled() || is_mic_muted()) {
		return core_text("PlayTape.AudioStatus.Muted", "Wyciszony (Wyłączony)");
	}
	if (mic_hotkey_mode_ == MicHotkeyMode::PushToTalk && !ptt_pressed_) {
		return "PTT (Oczekiwanie)";
	}
	return "Aktywny";
}

AudioChannelLevels AudioManager::get_mic_levels() const
{
	std::lock_guard<std::mutex> lock(levels_mutex_);
	return mic_levels_;
}

void AudioManager::set_mic_hotkey_mode(MicHotkeyMode mode)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	mic_hotkey_mode_ = mode;
	Config::instance().data().mic_hotkey_mode = mic_hotkey_mode_to_string(mode);

	if (!native_ready() || !mic_source_) {
		return;
	}
	if (mode == MicHotkeyMode::PushToTalk) {
		obs_source_set_muted(mic_source_, true);
	} else if (mode == MicHotkeyMode::ToggleMute) {
		obs_source_set_muted(mic_source_, !mic_enabled_);
	}
}

void AudioManager::apply_mic_muted_locked(bool muted)
{
	if (mic_source_) {
		obs_source_set_muted(mic_source_, muted);
	}
	mic_muted_ = muted;
}

void AudioManager::handle_mic_hotkey_event(bool pressed)
{
	std::unique_lock<std::recursive_mutex> lock(mutex_);
	ptt_pressed_ = pressed;

	if (mic_hotkey_mode_ == MicHotkeyMode::ToggleMute) {
		if (pressed) {
			const bool new_state = !mic_enabled_;
			lock.unlock();
			set_mic_enabled(new_state);
		}
		return;
	}

	const int muted = logic::hotkey_muted_state(mic_hotkey_mode_ == MicHotkeyMode::PushToTalk,
						    mic_hotkey_mode_ == MicHotkeyMode::PushToMute, pressed);
	if (muted >= 0) {
		apply_mic_muted_locked(muted == 1);
	}
}

// --- System Audio Management ---

void AudioManager::set_system_audio_enabled(bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	system_audio_enabled_ = enabled;
	Config::instance().data().system_audio_enabled = enabled;

	if (test_mode_ || !obs_initialized()) {
		return;
	}
	if (enabled) {
		ensure_system_source_locked();
		Logger::info("System audio capture (channel 10) ENABLED by user request.");
	} else {
		disable_system_channel_locked();
		Logger::info("System audio capture (channel 10) DISABLED (Privacy Protection).");
	}
	apply_audio_mixers_routing_locked();
}

bool AudioManager::is_system_audio_enabled() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	return system_audio_enabled_;
}

void AudioManager::set_system_audio_volume(float volume)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	system_audio_volume_ = std::clamp(volume, 0.0f, 2.0f);
	Config::instance().data().system_audio_volume = system_audio_volume_;

	if (!test_mode_ && system_source_) {
		obs_source_set_volume(system_source_, system_audio_volume_);
	}
}

float AudioManager::get_system_audio_volume() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && system_source_) {
		return obs_source_get_volume(system_source_);
	}
	return system_audio_volume_;
}

void AudioManager::set_system_audio_muted(bool muted)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	system_audio_muted_ = muted;
	if (!test_mode_ && system_source_) {
		obs_source_set_muted(system_source_, muted);
	}
}

bool AudioManager::is_system_audio_muted() const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!test_mode_ && system_source_) {
		return obs_source_muted(system_source_);
	}
	return system_audio_muted_;
}

std::string AudioManager::get_system_audio_status_text() const
{
	if (!is_system_audio_enabled()) {
		return core_text("PlayTape.AudioStatus.SystemOffPrivacy", "Wyłączony (ochrona prywatności)");
	}
	if (is_system_audio_muted()) {
		return "Wyciszony";
	}
	return core_text("PlayTape.AudioStatus.SystemActive", "Aktywny (Domyślny Pulpit)");
}

AudioChannelLevels AudioManager::get_system_audio_levels() const
{
	std::lock_guard<std::mutex> lock(levels_mutex_);
	return system_levels_;
}

// --- Audio Tracks ---

void AudioManager::set_audio_track_mode(AudioTrackMode mode)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	track_mode_ = mode;
	Config::instance().data().audio_track_mode = audio_track_mode_to_string(mode);

	apply_audio_mixers_routing_locked();
}

// --- Volmeter Callbacks ---

void AudioManager::update_channel_levels(AudioChannelLevels &target,
                                        const float magnitude[MAX_AUDIO_CHANNELS],
                                        const float peak[MAX_AUDIO_CHANNELS])
{
	// Magnitude and peak delivered by obs_volmeter are in dB (-infinity to 0.0)
	target.magnitude = logic::sanitize_level_db(std::max(magnitude[0], magnitude[1]));
	target.peak = logic::sanitize_level_db(std::max(peak[0], peak[1]));
	target.clipping = logic::is_clipping_peak(target.peak);
}

void AudioManager::store_levels(void *param, AudioChannelLevels AudioManager::*levels,
				const float magnitude[MAX_AUDIO_CHANNELS], const float peak[MAX_AUDIO_CHANNELS])
{
	auto *mgr = static_cast<AudioManager *>(param);
	if (!mgr) return;
	std::lock_guard<std::mutex> lock(mgr->levels_mutex_);
	mgr->update_channel_levels(mgr->*levels, magnitude, peak);
}

void AudioManager::game_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
                                   const float peak[MAX_AUDIO_CHANNELS],
                                   const float [MAX_AUDIO_CHANNELS])
{
	store_levels(param, &AudioManager::game_levels_, magnitude, peak);
}

void AudioManager::mic_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
                                  const float peak[MAX_AUDIO_CHANNELS],
                                  const float [MAX_AUDIO_CHANNELS])
{
	store_levels(param, &AudioManager::mic_levels_, magnitude, peak);
}

void AudioManager::system_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
                                     const float peak[MAX_AUDIO_CHANNELS],
                                     const float [MAX_AUDIO_CHANNELS])
{
	store_levels(param, &AudioManager::system_levels_, magnitude, peak);
}

void AudioManager::inject_levels(int channel_idx, float mag, float pk, bool clip)
{
	std::lock_guard<std::mutex> lock(levels_mutex_);
	AudioChannelLevels *target = nullptr;
	if (channel_idx == 1) target = &system_levels_;
	else if (channel_idx == 2) target = &game_levels_;
	else if (channel_idx == 3) target = &mic_levels_;

	if (target) {
		target->magnitude = mag;
		target->peak = pk;
		target->clipping = clip;
	}
}

} // namespace playtape::core
