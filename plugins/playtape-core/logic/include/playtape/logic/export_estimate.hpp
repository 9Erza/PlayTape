#pragma once

// ED-01b: rough size of a trimmed clip, proportional to the selected range. Exact for stream
// copy within a keyframe; an estimate for re-encoding presets (shown with "~").

#include <algorithm>
#include <cstdint>

namespace playtape::logic {

inline uint64_t estimate_trimmed_bytes(uint64_t total_bytes, int64_t duration_ms, int64_t in_ms, int64_t out_ms)
{
	if (duration_ms <= 0 || total_bytes == 0) {
		return 0;
	}
	in_ms = std::clamp<int64_t>(in_ms, 0, duration_ms);
	out_ms = std::clamp<int64_t>(out_ms, 0, duration_ms);
	if (out_ms <= in_ms) {
		return 0;
	}
	const long double fraction = static_cast<long double>(out_ms - in_ms) / static_cast<long double>(duration_ms);
	return static_cast<uint64_t>(static_cast<long double>(total_bytes) * fraction + 0.5L);
}

} // namespace playtape::logic
