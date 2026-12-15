#pragma once

// AU-01: PlayTape audio sources live outside the OBS-managed global audio range (1-6).
// Old versions used channels 1-3 and were saved by OBS as Desktop/Aux devices.

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace playtape::logic {

inline constexpr uint32_t kAudioChannelSystem = 10;
inline constexpr uint32_t kAudioChannelGame = 11;
inline constexpr uint32_t kAudioChannelMic = 12;

inline constexpr uint32_t kLegacyAudioChannels[] = {1, 2, 3};

// OBS saves global audio sources from channels 1-6. Older PlayTape builds put their
// sources there; after a restart OBS loads them back as Desktop Audio / Aux devices.
inline bool is_playtape_audio_source_name(std::string_view name)
{
	return name.rfind("PlayTape ", 0) == 0;
}

// Names of the PlayTape filters on the microphone, by OBS filter type id. nullptr = unknown filter.
inline const char *mic_filter_name(std::string_view filter_id)
{
	struct Entry {
		std::string_view id;
		const char *name;
	};
	constexpr Entry kEntries[] = {{"noise_suppress_filter", "PlayTape_NoiseSuppression"},
				      {"compressor_filter", "PlayTape_Compressor"},
				      {"limiter_filter", "PlayTape_Limiter"},
				      {"noise_gate_filter", "PlayTape_NoiseGate"}};
	for (const auto &entry : kEntries) {
		if (entry.id == filter_id) {
			return entry.name;
		}
	}
	return nullptr;
}

// OBS mixer bitmask per source: bit 0 = track 1 (master mix), bit 1 = track 2 (game), bit 2 = track 3 (mic).
struct MixerRouting {
	uint32_t game = 1;
	uint32_t mic = 1;
	uint32_t system = 1;
};

inline MixerRouting mixer_routing(bool multi_track)
{
	MixerRouting routing;
	if (multi_track) {
		routing.game |= 1u << 1;
		routing.mic |= 1u << 2;
	}
	return routing;
}

inline constexpr float kSilenceDb = -60.0f;

// A volmeter level in dB, clamped to [-60, 0]-ish: NaN, infinities and anything below -60 become -60.
inline float sanitize_level_db(float db)
{
	if (!std::isfinite(db) || db < kSilenceDb) {
		return kSilenceDb;
	}
	return db;
}

// Peak at or above this is shown as clipping.
inline bool is_clipping_peak(float peak_db)
{
	return peak_db >= -0.1f;
}

// Push-to-talk keeps the microphone muted until the key is held; push-to-mute is the opposite.
// Returns -1 when the key does not drive the mute state, otherwise 0/1 for "muted".
inline int hotkey_muted_state(bool push_to_talk, bool push_to_mute, bool pressed)
{
	if (push_to_talk) {
		return pressed ? 0 : 1;
	}
	if (push_to_mute) {
		return pressed ? 1 : 0;
	}
	return -1;
}

} // namespace playtape::logic
