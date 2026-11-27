#pragma once

// T-02b: recording math (bitrate table, replay buffer RAM sizing, resolutions). Pure C++.

#include <cstdint>
#include <utility>
#include <vector>

namespace playtape::logic {

enum class VideoCodec {
	AV1 = 0,
	HEVC = 1,
	H264 = 2
};

enum class RateControlMode {
	CQP = 0, // Constant Quality (Stała jakość, zalecana)
	CBR = 1  // Constant Bitrate (Stały bitrate)
};

inline uint32_t make_even(uint32_t v)
{
	return v & ~1u;
}

uint32_t calculate_cbr_bitrate_kbps(uint32_t width, uint32_t height, uint32_t fps, VideoCodec codec);
uint32_t calculate_recommended_replay_memory_mb(uint32_t duration_sec, uint32_t bitrate_kbps, RateControlMode rc,
					       uint32_t width = 1920, uint32_t height = 1080, uint32_t fps = 60,
					       VideoCodec codec = VideoCodec::AV1);
std::pair<uint32_t, uint32_t> downscale_preserving_aspect(uint32_t base_w, uint32_t base_h, uint32_t target_h);
std::vector<std::pair<uint32_t, uint32_t>> get_standard_resolutions(uint32_t base_width, uint32_t base_height);
bool is_ultrawide(uint32_t width, uint32_t height);

} // namespace playtape::logic
