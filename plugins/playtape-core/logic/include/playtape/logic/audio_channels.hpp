#pragma once

// AU-01: PlayTape audio sources live outside the OBS-managed global audio range (1-6).
// Old versions used channels 1-3 and were saved by OBS as Desktop/Aux devices.

#include <cstdint>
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

} // namespace playtape::logic
