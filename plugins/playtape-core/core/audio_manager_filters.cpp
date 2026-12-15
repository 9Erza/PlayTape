#include "audio_manager.hpp"
#include "config.hpp"
#include "logger.hpp"

#include "playtape/logic/audio_channels.hpp"

#include <string_view>

namespace playtape::core {

namespace {

// The voice preset (R-xx): noise suppression, compressor, limiter, in this order.
constexpr const char *kVoicePresetFilters[] = {"noise_suppress_filter", "compressor_filter", "limiter_filter"};

void fill_noise_suppress(obs_data_t *settings)
{
	obs_data_set_string(settings, "method", "rnnoise");
}

void fill_compressor(obs_data_t *settings)
{
	obs_data_set_double(settings, "ratio", 4.0);
	obs_data_set_double(settings, "threshold", -18.0);
	obs_data_set_int(settings, "attack_time", 6);
	obs_data_set_int(settings, "release_time", 60);
	obs_data_set_double(settings, "output_gain", 0.0);
}

void fill_limiter(obs_data_t *settings)
{
	obs_data_set_double(settings, "threshold", -2.0);
	obs_data_set_int(settings, "release_time", 60);
}

void fill_noise_gate(obs_data_t *settings)
{
	obs_data_set_double(settings, "open_threshold", -26.0);
	obs_data_set_double(settings, "close_threshold", -32.0);
}

struct FilterDefaults {
	std::string_view id;
	void (*fill)(obs_data_t *);
};

constexpr FilterDefaults kFilterDefaults[] = {{"noise_suppress_filter", fill_noise_suppress},
					      {"compressor_filter", fill_compressor},
					      {"limiter_filter", fill_limiter},
					      {"noise_gate_filter", fill_noise_gate}};

void fill_filter_defaults(obs_data_t *settings, std::string_view id)
{
	for (const auto &entry : kFilterDefaults) {
		if (entry.id == id) {
			entry.fill(settings);
			return;
		}
	}
}

obs_source_t *add_default_filter(obs_source_t *mic, const char *id, const char *name)
{
	obs_data_t *settings = obs_data_create();
	fill_filter_defaults(settings, id);
	obs_source_t *filter = obs_source_create_private(id, name, settings);
	obs_data_release(settings);
	if (filter) {
		obs_source_filter_add(mic, filter);
	}
	return filter;
}

// Enables or disables the named filter, creating it with the PlayTape defaults when it is needed and missing.
void set_filter_state(obs_source_t *mic, const char *id, bool enabled)
{
	const char *name = logic::mic_filter_name(id);
	obs_source_t *filter = obs_source_get_filter_by_name(mic, name);
	if (filter) {
		obs_source_set_enabled(filter, enabled);
	} else if (enabled) {
		filter = add_default_filter(mic, id, name);
	}
	if (filter) {
		obs_source_release(filter);
	}
}

bool filter_is_enabled(obs_source_t *mic, const char *name)
{
	obs_source_t *filter = obs_source_get_filter_by_name(mic, name);
	if (!filter) {
		return false;
	}
	const bool active = obs_source_enabled(filter);
	obs_source_release(filter);
	return active;
}

} // namespace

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

	if (!native_ready() || !mic_source_) {
		return;
	}
	for (const char *id : kVoicePresetFilters) {
		set_filter_state(mic_source_, id, enable);
	}
	Logger::info("Microphone Voice Preset " + std::string(enable ? "ENABLED" : "DISABLED"));
}

bool AudioManager::set_filter_enabled(const std::string &filter_id, bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!native_ready() || !mic_source_) {
		return true;
	}
	if (!logic::mic_filter_name(filter_id)) {
		return false;
	}
	set_filter_state(mic_source_, filter_id.c_str(), enabled);
	return true;
}

bool AudioManager::is_filter_enabled(const std::string &filter_id) const
{
	std::lock_guard<std::recursive_mutex> lock(mutex_);
	if (!native_ready() || !mic_source_) {
		return false;
	}
	const char *name = logic::mic_filter_name(filter_id);
	return name && filter_is_enabled(mic_source_, name);
}

} // namespace playtape::core
