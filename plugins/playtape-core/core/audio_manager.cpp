#include "audio_manager.hpp"
#include "core_text.hpp"
#include "window_string.hpp"
#include "logger.hpp"
#include "config.hpp"
#include "main_thread.hpp"

#include <obs-frontend-api.h>

#include "playtape/logic/audio_channels.hpp"

#include <cmath>
#include <algorithm>
#include <cstring>

namespace playtape::core {

namespace {

std::string format_audio_window_string(const GameIdentity &identity)
{
	return format_obs_window_string(identity.window_title, identity.window_class, identity.exe_name); // C-02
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
	if (mgr && (mgr->get_mic_hotkey_mode() == MicHotkeyMode::PushToTalk ||
	            mgr->get_mic_hotkey_mode() == MicHotkeyMode::PushToMute)) {
		mgr->handle_mic_hotkey_event(pressed);
	}
}

} // namespace

AudioManager &AudioManager::instance()
{
	static AudioManager s_instance;
	return s_instance;
}

bool AudioManager::initialize()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (initialized_) {
		return true;
	}

	Logger::info("Initializing AudioManager...");

	// Load configuration defaults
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

	if (!test_mode_ && obs_initialized()) {
		// Register global hotkeys via native OBS hotkey engine
		hotkey_toggle_mute_ = obs_hotkey_register_frontend(
			"PlayTape.ToggleMicMute",
			"PlayTape: Przełącz wyciszenie mikrofonu",
			hotkey_toggle_mute_callback,
			this);

		hotkey_ptt_ = obs_hotkey_register_frontend(
			"PlayTape.PushToTalk",
			"PlayTape: Naciśnij, aby mówić (Push-to-Talk)",
			hotkey_ptt_callback,
			this);
	}

	initialized_ = true;
	Logger::info("AudioManager initialized successfully.");
	return true;
}

void AudioManager::ensure_sources()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (test_mode_ || !obs_initialized()) {
		return;
	}

	if (migrate_legacy_channels_locked() > 0) {
		// AU-03: OBS keeps channels 1-6 in the scene collection, which is only written on a clean
		// exit. Save it now so the removal survives a crash or a killed process; otherwise the
		// legacy sources come back (and the migration runs again) on every start.
		post_to_main_delayed(1000, []() {
			obs_frontend_save();
			Logger::info("AudioManager: scene collection saved after legacy audio migration (AU-03).");
		});
	}

	if (sources_created_) {
		return;
	}

	Logger::info("AudioManager: Ensuring native audio sources are created...");

	// --- Channel 10: Desktop / System Audio (Default DISABLED for privacy) ---
	if (!system_audio_enabled_) {
		obs_set_output_source(logic::kAudioChannelSystem, nullptr);
		Logger::info("Desktop audio capture (channel 10) disabled by default for user privacy.");
	} else if (!system_source_) {
		obs_data_t *sys_settings = obs_data_create();
		obs_data_set_string(sys_settings, "device_id", "default");
		system_source_ = obs_source_create_private("wasapi_output_capture", "PlayTape System Audio", sys_settings);
		obs_data_release(sys_settings);
		if (system_source_) {
			obs_source_set_volume(system_source_, system_audio_volume_);
			obs_set_output_source(logic::kAudioChannelSystem, system_source_);
			if (!system_volmeter_) {
				system_volmeter_ = obs_volmeter_create(OBS_FADER_LOG);
				if (system_volmeter_) {
					obs_volmeter_attach_source(system_volmeter_, system_source_);
					obs_volmeter_add_callback(system_volmeter_, system_volmeter_cb, this);
				}
			}
		}
	}

	// --- Channel 11: Game Audio (wasapi_process_output_capture) ---
	if (!game_audio_source_) {
		obs_data_t *game_settings = obs_data_create();
		obs_data_set_string(game_settings, "window", "");
		obs_data_set_int(game_settings, "priority", 2); // WINDOW_PRIORITY_EXE
		game_audio_source_ = obs_source_create_private("wasapi_process_output_capture", "PlayTape Game Audio", game_settings);
		obs_data_release(game_settings);

		if (game_audio_source_) {
			obs_source_set_volume(game_audio_source_, 1.0f);
			obs_set_output_source(logic::kAudioChannelGame, game_audio_source_);
			if (!game_volmeter_) {
				game_volmeter_ = obs_volmeter_create(OBS_FADER_LOG);
				if (game_volmeter_) {
					obs_volmeter_attach_source(game_volmeter_, game_audio_source_);
					obs_volmeter_add_callback(game_volmeter_, game_volmeter_cb, this);
				}
			}
			Logger::info("Configured dedicated Game Audio on channel 11 (wasapi_process_output_capture).");
		} else {
			Logger::warning("Could not create wasapi_process_output_capture for Game Audio.");
		}
	}

	// --- Channel 12: Microphone (wasapi_input_capture, Default MUTED) ---
	if (!mic_source_) {
		obs_data_t *mic_settings = obs_data_create();
		obs_data_set_string(mic_settings, "device_id", current_mic_device_id_.c_str());
		mic_source_ = obs_source_create_private("wasapi_input_capture", "PlayTape Microphone", mic_settings);
		obs_data_release(mic_settings);

		if (mic_source_) {
			obs_source_set_volume(mic_source_, mic_volume_);
			obs_source_set_muted(mic_source_, !mic_enabled_);
			obs_set_output_source(logic::kAudioChannelMic, mic_source_);
			if (!mic_volmeter_) {
				mic_volmeter_ = obs_volmeter_create(OBS_FADER_LOG);
				if (mic_volmeter_) {
					obs_volmeter_attach_source(mic_volmeter_, mic_source_);
					obs_volmeter_add_callback(mic_volmeter_, mic_volmeter_cb, this);
				}
			}
			if (voice_preset_enabled_) {
				apply_voice_preset_locked(true);
			}
			Logger::info("Configured Microphone on channel 12 (Muted=" + std::string(mic_enabled_ ? "false" : "true") + ").");
		} else {
			Logger::warning("Could not create wasapi_input_capture for Microphone.");
		}
	}

	apply_audio_mixers_routing_locked();
	sources_created_ = true;
}

// AU-01: older PlayTape builds used OBS channels 1-3. OBS saves channels 1-6 as
// Desktop/Aux devices, so after a restart those sources come back and can enable the
// desktop/microphone capture without PlayTape knowing. Clear only sources PlayTape
// created (name prefix); user audio devices are left untouched.
int AudioManager::migrate_legacy_channels_locked()
{
	int removed = 0;
	for (uint32_t channel : logic::kLegacyAudioChannels) {
		obs_source_t *source = obs_get_output_source(channel);
		if (!source) {
			continue;
		}
		const char *name = obs_source_get_name(source);
		if (name && logic::is_playtape_audio_source_name(name)) {
			Logger::info("AudioManager: removing legacy PlayTape audio source '" + std::string(name) +
				     "' from OBS channel " + std::to_string(channel) + " (AU-01).");
			obs_set_output_source(channel, nullptr);
			++removed;
		}
		obs_source_release(source);
	}

	// AU-03: PlayTape's own audio sources are private now (never saved in the scene collection).
	// Public copies saved by older builds are loaded by OBS as orphans next to ours, each with its own
	// WASAPI capture ("Device '' failed to start"). Remove them by name.
	for (const char *legacy_name : {"PlayTape Game Audio", "PlayTape Microphone", "PlayTape System Audio"}) {
		obs_source_t *orphan = obs_get_source_by_name(legacy_name);
		if (!orphan) {
			continue;
		}
		Logger::info(std::string("AudioManager: removing saved legacy source '") + legacy_name + "' (AU-03).");
		obs_source_remove(orphan);
		obs_source_release(orphan);
		++removed;
	}
	return removed;
}

void AudioManager::release_sources()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (test_mode_ || !obs_initialized()) {
		return;
	}

	Logger::info("AudioManager: Releasing native audio sources...");

	if (game_volmeter_) {
		obs_volmeter_remove_callback(game_volmeter_, game_volmeter_cb, this);
		obs_volmeter_destroy(game_volmeter_);
		game_volmeter_ = nullptr;
	}
	if (mic_volmeter_) {
		obs_volmeter_remove_callback(mic_volmeter_, mic_volmeter_cb, this);
		obs_volmeter_destroy(mic_volmeter_);
		mic_volmeter_ = nullptr;
	}
	if (system_volmeter_) {
		obs_volmeter_remove_callback(system_volmeter_, system_volmeter_cb, this);
		obs_volmeter_destroy(system_volmeter_);
		system_volmeter_ = nullptr;
	}

	obs_set_output_source(logic::kAudioChannelSystem, nullptr);
	obs_set_output_source(logic::kAudioChannelGame, nullptr);
	obs_set_output_source(logic::kAudioChannelMic, nullptr);

	if (game_audio_source_) {
		obs_source_release(game_audio_source_);
		game_audio_source_ = nullptr;
	}
	if (mic_source_) {
		obs_source_release(mic_source_);
		mic_source_ = nullptr;
	}
	if (system_source_) {
		obs_source_release(system_source_);
		system_source_ = nullptr;
	}

	sources_created_ = false;
	Logger::info("AudioManager native audio sources released.");
}

void AudioManager::shutdown()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!initialized_) {
		return;
	}

	Logger::info("Shutting down AudioManager...");

	if (hotkey_toggle_mute_ != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(hotkey_toggle_mute_);
		hotkey_toggle_mute_ = OBS_INVALID_HOTKEY_ID;
	}
	if (hotkey_ptt_ != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(hotkey_ptt_);
		hotkey_ptt_ = OBS_INVALID_HOTKEY_ID;
	}

	if (game_volmeter_) {
		obs_volmeter_remove_callback(game_volmeter_, game_volmeter_cb, this);
		obs_volmeter_destroy(game_volmeter_);
		game_volmeter_ = nullptr;
	}
	if (mic_volmeter_) {
		obs_volmeter_remove_callback(mic_volmeter_, mic_volmeter_cb, this);
		obs_volmeter_destroy(mic_volmeter_);
		mic_volmeter_ = nullptr;
	}
	if (system_volmeter_) {
		obs_volmeter_remove_callback(system_volmeter_, system_volmeter_cb, this);
		obs_volmeter_destroy(system_volmeter_);
		system_volmeter_ = nullptr;
	}

	if (game_audio_source_) {
		obs_set_output_source(logic::kAudioChannelGame, nullptr);
		obs_source_release(game_audio_source_);
		game_audio_source_ = nullptr;
	}
	if (mic_source_) {
		obs_set_output_source(logic::kAudioChannelMic, nullptr);
		obs_source_release(mic_source_);
		mic_source_ = nullptr;
	}
	if (system_source_) {
		obs_set_output_source(logic::kAudioChannelSystem, nullptr);
		obs_source_release(system_source_);
		system_source_ = nullptr;
	}

	sources_created_ = false;
	initialized_ = false;
	Logger::info("AudioManager shut down cleanly.");
}

// --- Game Audio Management ---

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

	if (!game_audio_source_) {
		obs_data_t *settings = obs_data_create();
		obs_data_set_int(settings, "priority", 2);
		game_audio_source_ = obs_source_create_private("wasapi_process_output_capture", "PlayTape Game Audio", settings);
		obs_data_release(settings);
		if (game_audio_source_) {
			obs_set_output_source(logic::kAudioChannelGame, game_audio_source_);
			if (!game_volmeter_) {
				game_volmeter_ = obs_volmeter_create(OBS_FADER_LOG);
				obs_volmeter_attach_source(game_volmeter_, game_audio_source_);
				obs_volmeter_add_callback(game_volmeter_, game_volmeter_cb, this);
			}
		}
	}

	if (game_audio_source_) {
		std::string win_str = format_audio_window_string(identity);
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "window", win_str.c_str());
		obs_data_set_int(settings, "priority", 2); // WINDOW_PRIORITY_EXE
		obs_source_update(game_audio_source_, settings);
		obs_data_release(settings);

		// Apply profile volume & mute
		obs_source_set_volume(game_audio_source_, profile.game_audio_volume);
		obs_source_set_muted(game_audio_source_, profile.game_audio_muted);

		Logger::info("Mapped Game Audio to window '" + win_str + "' (Vol=" +
		             std::to_string(static_cast<int>(profile.game_audio_volume * 100)) + "%).");
	}

	// Handle per-game microphone override if specified
	if (profile.mic_enabled_override) {
		set_mic_enabled(profile.mic_enabled);
		if (profile.mic_volume_override >= 0.0f) {
			set_mic_volume(profile.mic_volume_override);
		}
	}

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
	std::vector<AudioDeviceInfo> devices;
	if (test_mode_ || !obs_initialized()) {
		devices.push_back({"default", core_text("PlayTape.AudioStatus.DefaultDevice", "Domyślne urządzenie Windows")});
		devices.push_back({"mic1", "Mikrofon Realtek(R) Audio"});
		return devices;
	}

	obs_properties_t *props = obs_get_source_properties("wasapi_input_capture");
	if (props) {
		obs_property_t *prop = obs_properties_get(props, "device_id");
		if (prop) {
			size_t count = obs_property_list_item_count(prop);
			for (size_t i = 0; i < count; ++i) {
				const char *name = obs_property_list_item_name(prop, i);
				const char *val = obs_property_list_item_string(prop, i);
				if (name && val) {
					devices.push_back({val, name});
				}
			}
		}
		obs_properties_destroy(props);
	}

	if (devices.empty()) {
		devices.push_back({"default", core_text("PlayTape.AudioStatus.DefaultDevice", "Domyślne urządzenie Windows")});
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
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "device_id", current_mic_device_id_.c_str());
		mic_source_ = obs_source_create_private("wasapi_input_capture", "PlayTape Microphone", settings);
		obs_data_release(settings);
		if (mic_source_) {
			obs_source_set_muted(mic_source_, !mic_enabled_);
			obs_source_set_volume(mic_source_, mic_volume_);
			obs_set_output_source(logic::kAudioChannelMic, mic_source_);
		}
		return mic_source_ != nullptr;
	}

	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "device_id", current_mic_device_id_.c_str());
	obs_source_update(mic_source_, settings);
	obs_data_release(settings);

	Logger::info("Microphone device updated to '" + current_mic_device_id_ + "'.");
	return true;
}

std::string AudioManager::get_mic_device_name() const
{
	auto devices = get_available_microphones();
	for (const auto &dev : devices) {
		if (dev.id == current_mic_device_id_) {
			return dev.name;
		}
	}
	if (current_mic_device_id_ == "default") {
		return core_text("PlayTape.AudioStatus.DefaultDevice", "Domyślne urządzenie Windows");
	}
	return core_text_arg("PlayTape.AudioStatus.UnknownDevice", "Nieznane urządzenie (%1)", current_mic_device_id_);
}

bool AudioManager::is_mic_device_connected() const
{
	if (current_mic_device_id_ == "default") {
		return true;
	}
	auto devices = get_available_microphones();
	for (const auto &dev : devices) {
		if (dev.id == current_mic_device_id_) {
			return true;
		}
	}
	return false;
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

	if (!mic_source_ && enabled) {
		obs_data_t *settings = obs_data_create();
		obs_data_set_string(settings, "device_id", current_mic_device_id_.c_str());
		mic_source_ = obs_source_create_private("wasapi_input_capture", "PlayTape Microphone", settings);
		obs_data_release(settings);
		if (mic_source_) {
			obs_set_output_source(logic::kAudioChannelMic, mic_source_);
			if (!mic_volmeter_) {
				mic_volmeter_ = obs_volmeter_create(OBS_FADER_LOG);
				obs_volmeter_attach_source(mic_volmeter_, mic_source_);
				obs_volmeter_add_callback(mic_volmeter_, mic_volmeter_cb, this);
			}
		}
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

	if (test_mode_ || !obs_initialized()) {
		return;
	}

	if (mode == MicHotkeyMode::PushToTalk) {
		if (mic_source_) {
			obs_source_set_muted(mic_source_, true);
		}
	} else if (mode == MicHotkeyMode::ToggleMute) {
		if (mic_source_) {
			obs_source_set_muted(mic_source_, !mic_enabled_);
		}
	}
}

void AudioManager::handle_mic_hotkey_event(bool pressed)
{
	std::unique_lock<std::recursive_mutex> lock(mutex_);
	ptt_pressed_ = pressed;

	if (mic_hotkey_mode_ == MicHotkeyMode::ToggleMute && pressed) {
		bool new_state = !mic_enabled_;
		lock.unlock();
		set_mic_enabled(new_state);
		return;
	}

	if (mic_hotkey_mode_ == MicHotkeyMode::PushToTalk) {
		if (mic_source_) {
			obs_source_set_muted(mic_source_, !pressed);
		}
		mic_muted_ = !pressed;
	} else if (mic_hotkey_mode_ == MicHotkeyMode::PushToMute) {
		if (mic_source_) {
			obs_source_set_muted(mic_source_, pressed);
		}
		mic_muted_ = pressed;
	}
}

// --- Microphone Filters & Voice Preset ---

bool AudioManager::apply_voice_preset(bool enable)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	apply_voice_preset_locked(enable);
	return true;
}

void AudioManager::apply_voice_preset_locked(bool enable)
{
	voice_preset_enabled_ = enable;
	Config::instance().data().mic_voice_preset_enabled = enable;

	if (test_mode_ || !obs_initialized() || !mic_source_) {
		return;
	}

	// 1. Noise Suppression (RNNoise)
	obs_source_t *ns_filter = obs_source_get_filter_by_name(mic_source_, "PlayTape_NoiseSuppression");
	if (enable) {
		if (!ns_filter) {
			obs_data_t *s = obs_data_create();
			obs_data_set_string(s, "method", "rnnoise");
			ns_filter = obs_source_create_private("noise_suppress_filter", "PlayTape_NoiseSuppression", s);
			obs_source_filter_add(mic_source_, ns_filter);
			obs_data_release(s);
		} else {
			obs_source_set_enabled(ns_filter, true);
		}
	} else if (ns_filter) {
		obs_source_set_enabled(ns_filter, false);
	}
	if (ns_filter) obs_source_release(ns_filter);

	// 2. Compressor (ratio 4.0, threshold -18 dB)
	obs_source_t *comp_filter = obs_source_get_filter_by_name(mic_source_, "PlayTape_Compressor");
	if (enable) {
		if (!comp_filter) {
			obs_data_t *s = obs_data_create();
			obs_data_set_double(s, "ratio", 4.0);
			obs_data_set_double(s, "threshold", -18.0);
			obs_data_set_int(s, "attack_time", 6);
			obs_data_set_int(s, "release_time", 60);
			obs_data_set_double(s, "output_gain", 0.0);
			comp_filter = obs_source_create_private("compressor_filter", "PlayTape_Compressor", s);
			obs_source_filter_add(mic_source_, comp_filter);
			obs_data_release(s);
		} else {
			obs_source_set_enabled(comp_filter, true);
		}
	} else if (comp_filter) {
		obs_source_set_enabled(comp_filter, false);
	}
	if (comp_filter) obs_source_release(comp_filter);

	// 3. Limiter (threshold -2 dB)
	obs_source_t *lim_filter = obs_source_get_filter_by_name(mic_source_, "PlayTape_Limiter");
	if (enable) {
		if (!lim_filter) {
			obs_data_t *s = obs_data_create();
			obs_data_set_double(s, "threshold", -2.0);
			obs_data_set_int(s, "release_time", 60);
			lim_filter = obs_source_create_private("limiter_filter", "PlayTape_Limiter", s);
			obs_source_filter_add(mic_source_, lim_filter);
			obs_data_release(s);
		} else {
			obs_source_set_enabled(lim_filter, true);
		}
	} else if (lim_filter) {
		obs_source_set_enabled(lim_filter, false);
	}
	if (lim_filter) obs_source_release(lim_filter);

	Logger::info("Microphone Voice Preset " + std::string(enable ? "ENABLED" : "DISABLED"));
}

bool AudioManager::set_filter_enabled(const std::string &filter_id, bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (test_mode_ || !obs_initialized() || !mic_source_) {
		return true;
	}

	std::string filter_name;
	if (filter_id == "noise_suppress_filter") filter_name = "PlayTape_NoiseSuppression";
	else if (filter_id == "compressor_filter") filter_name = "PlayTape_Compressor";
	else if (filter_id == "limiter_filter") filter_name = "PlayTape_Limiter";
	else if (filter_id == "noise_gate_filter") filter_name = "PlayTape_NoiseGate";
	else return false;

	obs_source_t *filter = obs_source_get_filter_by_name(mic_source_, filter_name.c_str());
	if (enabled) {
		if (!filter) {
			obs_data_t *s = obs_data_create();
			if (filter_id == "noise_gate_filter") {
				obs_data_set_double(s, "open_threshold", -26.0);
				obs_data_set_double(s, "close_threshold", -32.0);
			} else if (filter_id == "noise_suppress_filter") {
				obs_data_set_string(s, "method", "rnnoise");
			} else if (filter_id == "compressor_filter") {
				obs_data_set_double(s, "ratio", 4.0);
				obs_data_set_double(s, "threshold", -18.0);
			} else if (filter_id == "limiter_filter") {
				obs_data_set_double(s, "threshold", -2.0);
			}
			filter = obs_source_create_private(filter_id.c_str(), filter_name.c_str(), s);
			obs_source_filter_add(mic_source_, filter);
			obs_data_release(s);
		} else {
			obs_source_set_enabled(filter, true);
		}
	} else if (filter) {
		obs_source_set_enabled(filter, false);
	}

	if (filter) obs_source_release(filter);
	return true;
}

bool AudioManager::is_filter_enabled(const std::string &filter_id) const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (test_mode_ || !obs_initialized() || !mic_source_) {
		return false;
	}
	std::string filter_name;
	if (filter_id == "noise_suppress_filter") filter_name = "PlayTape_NoiseSuppression";
	else if (filter_id == "compressor_filter") filter_name = "PlayTape_Compressor";
	else if (filter_id == "limiter_filter") filter_name = "PlayTape_Limiter";
	else if (filter_id == "noise_gate_filter") filter_name = "PlayTape_NoiseGate";
	else return false;

	obs_source_t *filter = obs_source_get_filter_by_name(mic_source_, filter_name.c_str());
	if (!filter) return false;
	bool active = obs_source_enabled(filter);
	obs_source_release(filter);
	return active;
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
		if (!system_source_) {
			obs_data_t *s = obs_data_create();
			obs_data_set_string(s, "device_id", "default");
			system_source_ = obs_source_create_private("wasapi_output_capture", "PlayTape System Audio", s);
			obs_data_release(s);
		}
		if (system_source_) {
			obs_source_set_volume(system_source_, system_audio_volume_);
			obs_set_output_source(logic::kAudioChannelSystem, system_source_);
			if (!system_volmeter_) {
				system_volmeter_ = obs_volmeter_create(OBS_FADER_LOG);
				obs_volmeter_attach_source(system_volmeter_, system_source_);
				obs_volmeter_add_callback(system_volmeter_, system_volmeter_cb, this);
			}
		}
		Logger::info("System audio capture (channel 10) ENABLED by user request.");
	} else {
		obs_set_output_source(logic::kAudioChannelSystem, nullptr);
		if (system_volmeter_) {
			obs_volmeter_detach_source(system_volmeter_);
		}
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

// --- Audio Tracks & Routing ---

void AudioManager::set_audio_track_mode(AudioTrackMode mode)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	track_mode_ = mode;
	Config::instance().data().audio_track_mode = audio_track_mode_to_string(mode);

	apply_audio_mixers_routing_locked();
}

void AudioManager::apply_audio_mixers_routing()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	apply_audio_mixers_routing_locked();
}

void AudioManager::apply_audio_mixers_routing_locked()
{
	if (test_mode_ || !obs_initialized()) {
		return;
	}

	// OBS Audio Mixers Bitmask:
	// Bit 0 = Track 1 (Final Master Mix)
	// Bit 1 = Track 2 (Game Audio Only)
	// Bit 2 = Track 3 (Microphone Only)
	uint32_t game_mixers = (1 << 0);
	uint32_t mic_mixers = (1 << 0);
	uint32_t sys_mixers = (1 << 0);

	if (track_mode_ == AudioTrackMode::MultiTrack) {
		game_mixers |= (1 << 1); // Track 1 + Track 2
		mic_mixers |= (1 << 2);  // Track 1 + Track 3
		sys_mixers |= (1 << 0);  // Track 1 only
	}

	if (game_audio_source_) {
		obs_source_set_audio_mixers(game_audio_source_, game_mixers);
	}
	if (mic_source_) {
		obs_source_set_audio_mixers(mic_source_, mic_mixers);
	}
	if (system_source_) {
		obs_source_set_audio_mixers(system_source_, sys_mixers);
	}

	Logger::info("Applied audio mixer routing: Mode=" + std::string(audio_track_mode_to_string(track_mode_)) +
	             " (Game=0x" + std::to_string(game_mixers) + ", Mic=0x" + std::to_string(mic_mixers) + ").");
}

// --- Volmeter Callbacks ---

void AudioManager::update_channel_levels(AudioChannelLevels &target,
                                        const float magnitude[MAX_AUDIO_CHANNELS],
                                        const float peak[MAX_AUDIO_CHANNELS])
{
	// Magnitude and peak delivered by obs_volmeter are in dB (-infinity to 0.0)
	float mag = std::max(magnitude[0], magnitude[1]);
	float pk = std::max(peak[0], peak[1]);

	if (std::isnan(mag) || std::isinf(mag) || mag < -60.0f) mag = -60.0f;
	if (std::isnan(pk) || std::isinf(pk) || pk < -60.0f) pk = -60.0f;

	target.magnitude = mag;
	target.peak = pk;
	target.clipping = (pk >= -0.1f);
}

void AudioManager::game_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
                                   const float peak[MAX_AUDIO_CHANNELS],
                                   const float [MAX_AUDIO_CHANNELS])
{
	auto *mgr = static_cast<AudioManager *>(param);
	if (!mgr) return;
	std::lock_guard<std::mutex> lock(mgr->levels_mutex_);
	mgr->update_channel_levels(mgr->game_levels_, magnitude, peak);
}

void AudioManager::mic_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
                                  const float peak[MAX_AUDIO_CHANNELS],
                                  const float [MAX_AUDIO_CHANNELS])
{
	auto *mgr = static_cast<AudioManager *>(param);
	if (!mgr) return;
	std::lock_guard<std::mutex> lock(mgr->levels_mutex_);
	mgr->update_channel_levels(mgr->mic_levels_, magnitude, peak);
}

void AudioManager::system_volmeter_cb(void *param, const float magnitude[MAX_AUDIO_CHANNELS],
                                     const float peak[MAX_AUDIO_CHANNELS],
                                     const float [MAX_AUDIO_CHANNELS])
{
	auto *mgr = static_cast<AudioManager *>(param);
	if (!mgr) return;
	std::lock_guard<std::mutex> lock(mgr->levels_mutex_);
	mgr->update_channel_levels(mgr->system_levels_, magnitude, peak);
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
