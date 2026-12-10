#pragma once

// R-08: how much free disk space a game session needs before the first replay save. Pure C++.

#include "playtape/logic/recording_math.hpp"

#include <cstdint>
#include <string_view>

namespace playtape::logic {

// Room for a few saved replays, not only the first one.
constexpr uint64_t kDiskEstimateReplayCount = 3;
// The replay controller rejects a save below 250 MB free, so never ask for less.
constexpr uint64_t kMinReplayFreeBytes = 250ULL * 1024 * 1024;

// Codec family of an OBS encoder id ("amd_av1", "obs_nvenc_hevc_tex", "x264", ...).
inline VideoCodec codec_from_encoder_id(std::string_view id)
{
	if (id.find("av1") != std::string_view::npos) {
		return VideoCodec::AV1;
	}
	if (id.find("hevc") != std::string_view::npos || id.find("h265") != std::string_view::npos) {
		return VideoCodec::HEVC;
	}
	return VideoCodec::H264;
}

// Expected file bitrate. cbr_video_kbps = 0 means constant quality (or unknown), where the
// bitrate table plus 25% motion headroom is used. Audio overhead matches the RAM buffer sizing.
inline uint32_t estimate_replay_bitrate_kbps(uint32_t cbr_video_kbps, uint32_t width, uint32_t height, uint32_t fps,
					     VideoCodec codec)
{
	const uint32_t video_kbps = cbr_video_kbps > 0
					    ? cbr_video_kbps
					    : calculate_cbr_bitrate_kbps(width, height, fps, codec) * 5 / 4;
	return video_kbps + 320;
}

// bitrate x buffer length x 3, in bytes (kbps = 1000 bits per second).
inline uint64_t estimate_required_disk_bytes(uint32_t bitrate_kbps, uint32_t buffer_seconds)
{
	const uint64_t bytes = static_cast<uint64_t>(bitrate_kbps) * 125 * buffer_seconds * kDiskEstimateReplayCount;
	return bytes > kMinReplayFreeBytes ? bytes : kMinReplayFreeBytes;
}

} // namespace playtape::logic
