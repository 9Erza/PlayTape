#include "audio_manager.hpp"
#include "logger.hpp"
#include "main_thread.hpp"

#include <obs-frontend-api.h>

#include "playtape/logic/audio_channels.hpp"

namespace playtape::core {

namespace {

constexpr int kWindowPriorityExe = 2; // WINDOW_PRIORITY_EXE

obs_source_t *create_private_source(const char *type, const char *name, obs_data_t *settings)
{
	obs_source_t *source = obs_source_create_private(type, name, settings);
	obs_data_release(settings);
	return source;
}

obs_source_t *create_system_source()
{
	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "device_id", "default");
	return create_private_source("wasapi_output_capture", "PlayTape System Audio", settings);
}

obs_source_t *create_game_source()
{
	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "window", "");
	obs_data_set_int(settings, "priority", kWindowPriorityExe);
	return create_private_source("wasapi_process_output_capture", "PlayTape Game Audio", settings);
}

obs_source_t *create_mic_source(const std::string &device_id)
{
	obs_data_t *settings = obs_data_create();
	obs_data_set_string(settings, "device_id", device_id.c_str());
	return create_private_source("wasapi_input_capture", "PlayTape Microphone", settings);
}

obs_volmeter_t *attach_volmeter(obs_source_t *source, obs_volmeter_updated_t callback, void *param)
{
	obs_volmeter_t *meter = obs_volmeter_create(OBS_FADER_LOG);
	if (meter) {
		obs_volmeter_attach_source(meter, source);
		obs_volmeter_add_callback(meter, callback, param);
	}
	return meter;
}

void drop_volmeter(obs_volmeter_t *&meter, obs_volmeter_updated_t callback, void *param)
{
	if (!meter) {
		return;
	}
	obs_volmeter_remove_callback(meter, callback, param);
	obs_volmeter_destroy(meter);
	meter = nullptr;
}

void drop_source(obs_source_t *&source, uint32_t channel)
{
	if (!source) {
		return;
	}
	obs_set_output_source(channel, nullptr);
	obs_source_release(source);
	source = nullptr;
}

void unregister_hotkey(obs_hotkey_id &id)
{
	if (id != OBS_INVALID_HOTKEY_ID) {
		obs_hotkey_unregister(id);
		id = OBS_INVALID_HOTKEY_ID;
	}
}

void set_mixers(obs_source_t *source, uint32_t mixers)
{
	if (source) {
		obs_source_set_audio_mixers(source, mixers);
	}
}

// AU-01: removes sources PlayTape created on the old channels 1-3 (name prefix); user devices stay.
int remove_legacy_channel_sources()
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
	return removed;
}

// AU-03: PlayTape's own audio sources are private now (never saved in the scene collection).
// Public copies saved by older builds come back as orphans, each with its own WASAPI capture
// ("Device '' failed to start"). Remove them by name.
int remove_orphan_sources()
{
	int removed = 0;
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

// AU-03: OBS keeps channels 1-6 in the scene collection, which is only written on a clean exit.
// Save it now so the removal survives a crash; otherwise the legacy sources come back on every start.
void save_scene_collection_soon()
{
	post_to_main_delayed(1000, []() {
		obs_frontend_save();
		Logger::info("AudioManager: scene collection saved after legacy audio migration (AU-03).");
	});
}

} // namespace

// --- Channel 10: desktop / system audio (disabled by default for privacy) ---

bool AudioManager::ensure_system_source_locked()
{
	if (!system_source_) {
		system_source_ = create_system_source();
	}
	if (!system_source_) {
		return false;
	}
	obs_source_set_volume(system_source_, system_audio_volume_);
	obs_set_output_source(logic::kAudioChannelSystem, system_source_);
	if (system_volmeter_) {
		obs_volmeter_attach_source(system_volmeter_, system_source_); // re-attach after a disable
	} else {
		system_volmeter_ = attach_volmeter(system_source_, system_volmeter_cb, this);
	}
	return true;
}

void AudioManager::disable_system_channel_locked()
{
	obs_set_output_source(logic::kAudioChannelSystem, nullptr);
	if (system_volmeter_) {
		obs_volmeter_detach_source(system_volmeter_);
	}
}

void AudioManager::configure_system_channel_locked()
{
	if (system_audio_enabled_) {
		ensure_system_source_locked();
		return;
	}
	disable_system_channel_locked();
	Logger::info("Desktop audio capture (channel 10) disabled by default for user privacy.");
}

// --- Channel 11: game audio ---

bool AudioManager::ensure_game_source_locked()
{
	if (!game_audio_source_) {
		game_audio_source_ = create_game_source();
		if (!game_audio_source_) {
			Logger::warning("Could not create wasapi_process_output_capture for Game Audio.");
			return false;
		}
		obs_source_set_volume(game_audio_source_, 1.0f);
		obs_set_output_source(logic::kAudioChannelGame, game_audio_source_);
		Logger::info("Configured dedicated Game Audio on channel 11 (wasapi_process_output_capture).");
	}
	if (!game_volmeter_) {
		game_volmeter_ = attach_volmeter(game_audio_source_, game_volmeter_cb, this);
	}
	return true;
}

// --- Channel 12: microphone (muted until the user enables it) ---

bool AudioManager::ensure_mic_source_locked()
{
	if (!mic_source_) {
		mic_source_ = create_mic_source(current_mic_device_id_);
		if (!mic_source_) {
			Logger::warning("Could not create wasapi_input_capture for Microphone.");
			return false;
		}
		obs_source_set_volume(mic_source_, mic_volume_);
		obs_source_set_muted(mic_source_, !mic_enabled_);
		obs_set_output_source(logic::kAudioChannelMic, mic_source_);
		if (voice_preset_enabled_) {
			apply_voice_preset_locked(true);
		}
		Logger::info("Configured Microphone on channel 12 (Muted=" + std::string(mic_enabled_ ? "false" : "true") + ").");
	}
	if (!mic_volmeter_) {
		mic_volmeter_ = attach_volmeter(mic_source_, mic_volmeter_cb, this);
	}
	return true;
}

void AudioManager::ensure_sources()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (test_mode_ || !obs_initialized()) {
		return;
	}
	if (migrate_legacy_channels_locked() > 0) {
		save_scene_collection_soon();
	}
	if (sources_created_) {
		return;
	}

	Logger::info("AudioManager: Ensuring native audio sources are created...");
	configure_system_channel_locked();
	ensure_game_source_locked();
	ensure_mic_source_locked();
	apply_audio_mixers_routing_locked();
	sources_created_ = true;
}

// AU-01: older PlayTape builds used OBS channels 1-3. OBS saves channels 1-6 as Desktop/Aux
// devices, so after a restart those sources come back and can enable the capture without PlayTape knowing.
int AudioManager::migrate_legacy_channels_locked()
{
	return remove_legacy_channel_sources() + remove_orphan_sources();
}

// --- Release ---

void AudioManager::release_volmeters_locked()
{
	drop_volmeter(game_volmeter_, game_volmeter_cb, this);
	drop_volmeter(mic_volmeter_, mic_volmeter_cb, this);
	drop_volmeter(system_volmeter_, system_volmeter_cb, this);
}

void AudioManager::release_sources_locked()
{
	drop_source(game_audio_source_, logic::kAudioChannelGame);
	drop_source(mic_source_, logic::kAudioChannelMic);
	drop_source(system_source_, logic::kAudioChannelSystem);
	sources_created_ = false;
}

void AudioManager::release_sources()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (test_mode_ || !obs_initialized()) {
		return;
	}

	Logger::info("AudioManager: Releasing native audio sources...");
	release_volmeters_locked();
	obs_set_output_source(logic::kAudioChannelSystem, nullptr);
	obs_set_output_source(logic::kAudioChannelGame, nullptr);
	obs_set_output_source(logic::kAudioChannelMic, nullptr);
	release_sources_locked();
	Logger::info("AudioManager native audio sources released.");
}

void AudioManager::unregister_hotkeys_locked()
{
	unregister_hotkey(hotkey_toggle_mute_);
	unregister_hotkey(hotkey_ptt_);
}

void AudioManager::shutdown()
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!initialized_) {
		return;
	}

	Logger::info("Shutting down AudioManager...");
	unregister_hotkeys_locked();
	release_volmeters_locked();
	release_sources_locked();
	initialized_ = false;
	Logger::info("AudioManager shut down cleanly.");
}

// --- Audio tracks & routing ---

void AudioManager::apply_audio_mixers_routing_locked()
{
	if (test_mode_ || !obs_initialized()) {
		return;
	}

	const auto routing = logic::mixer_routing(track_mode_ == AudioTrackMode::MultiTrack);
	set_mixers(game_audio_source_, routing.game);
	set_mixers(mic_source_, routing.mic);
	set_mixers(system_source_, routing.system);

	Logger::info("Applied audio mixer routing: Mode=" + std::string(audio_track_mode_to_string(track_mode_)) +
		     " (Game=0x" + std::to_string(routing.game) + ", Mic=0x" + std::to_string(routing.mic) + ").");
}

} // namespace playtape::core
