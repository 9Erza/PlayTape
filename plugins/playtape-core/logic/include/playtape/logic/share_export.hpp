#pragma once

// L-06: "for sharing" export presets. Picks a video bitrate so a clip of the given length
// fits a size limit (Discord free 10 MB, Nitro/WhatsApp 50 MB) and lowers the resolution
// to 720p when the bitrate would be too low for a sharp 1080p picture.

#include <algorithm>
#include <cstdint>

namespace playtape::logic {

struct ShareEncodePlan {
	bool feasible = false;
	int video_kbps = 0;
	int audio_kbps = 128;
	int max_height = 0;          // 0 = keep the source size, 720 = downscale
	int64_t max_duration_ms = 0; // longest clip that still fits (for the "shorten it" hint)
};

constexpr uint64_t kDiscordLimitBytes = 10ULL * 1000 * 1000;      // Discord counts in decimal MB
constexpr uint64_t kDiscordNitroLimitBytes = 50ULL * 1000 * 1000; // also fits WhatsApp video

inline ShareEncodePlan plan_share_export(uint64_t limit_bytes, int64_t duration_ms)
{
	constexpr int kAudioKbps = 128;
	constexpr int kMinVideoKbps = 400;   // below this the picture is unusable
	constexpr int kMaxVideoKbps = 12000; // no point going higher for sharing
	constexpr int k720pBelowKbps = 3500; // 1080p needs more than this to look sharp
	constexpr double kSafety = 0.92;     // container overhead + rate control overshoot

	ShareEncodePlan plan;
	plan.audio_kbps = kAudioKbps;
	if (limit_bytes == 0) {
		return plan;
	}
	const double budget_kbits = static_cast<double>(limit_bytes) * 8.0 / 1000.0 * kSafety;
	plan.max_duration_ms =
		static_cast<int64_t>(budget_kbits / static_cast<double>(kMinVideoKbps + kAudioKbps) * 1000.0);
	if (duration_ms <= 0) {
		return plan;
	}
	const double seconds = static_cast<double>(duration_ms) / 1000.0;
	const int video = static_cast<int>(budget_kbits / seconds) - kAudioKbps;
	if (video < kMinVideoKbps) {
		return plan; // too long for this limit
	}
	plan.feasible = true;
	plan.video_kbps = std::min(video, kMaxVideoKbps);
	plan.max_height = plan.video_kbps < k720pBelowKbps ? 720 : 0;
	return plan;
}

} // namespace playtape::logic
