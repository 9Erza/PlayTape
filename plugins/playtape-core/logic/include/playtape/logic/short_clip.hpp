#pragma once

// UX-07a: "save only the last N seconds" from the one OBS replay buffer = save the whole buffer,
// then cut the tail with a stream copy. Pure range math.

#include <cstdint>

namespace playtape::logic {

struct TrimRange {
	bool needed = false; // false: the saved clip is already short enough, keep it as is
	int64_t in_ms = 0;
	int64_t out_ms = 0;
};

inline TrimRange short_clip_range(int64_t duration_ms, int64_t keep_ms)
{
	TrimRange r;
	constexpr int64_t kTolerance = 1000; // stream copy cuts on keyframes; 1 s difference is not worth a file
	if (duration_ms <= 0 || keep_ms <= 0 || duration_ms <= keep_ms + kTolerance) {
		return r;
	}
	r.needed = true;
	r.in_ms = duration_ms - keep_ms;
	r.out_ms = duration_ms;
	return r;
}

} // namespace playtape::logic
