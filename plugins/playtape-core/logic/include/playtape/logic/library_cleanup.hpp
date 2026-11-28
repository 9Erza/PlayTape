#pragma once

// UX-07b: "maximum library size". When the clips on disk exceed the limit, the oldest clips that are
// not favorites (and not the clip just saved) are chosen until the library fits again. The caller
// moves them to the Recycle Bin; nothing is ever deleted permanently.

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace playtape::logic {

struct CleanupCandidate {
	std::string id;
	uint64_t size_bytes = 0;
	int64_t created_at = 0;
	bool favorite = false;
	bool missing = false; // file not on disk: takes no space, nothing to move
};

struct CleanupPlan {
	std::vector<std::string> ids; // oldest first
	uint64_t total_bytes = 0;     // library size before the cleanup
	uint64_t freed_bytes = 0;
	bool still_over = false; // favorites alone exceed the limit
};

inline CleanupPlan plan_library_cleanup(std::vector<CleanupCandidate> clips, uint64_t limit_bytes,
					const std::string &protected_id = {})
{
	CleanupPlan plan;
	for (const auto &c : clips) {
		if (!c.missing) plan.total_bytes += c.size_bytes;
	}
	if (limit_bytes == 0 || plan.total_bytes <= limit_bytes) {
		return plan;
	}
	std::stable_sort(clips.begin(), clips.end(),
			 [](const CleanupCandidate &a, const CleanupCandidate &b) { return a.created_at < b.created_at; });
	for (const auto &c : clips) {
		if (plan.total_bytes - plan.freed_bytes <= limit_bytes) break;
		if (c.favorite || c.missing || c.id == protected_id || c.size_bytes == 0) continue;
		plan.ids.push_back(c.id);
		plan.freed_bytes += c.size_bytes;
	}
	plan.still_over = plan.total_bytes - plan.freed_bytes > limit_bytes;
	return plan;
}

inline uint64_t gigabytes_to_bytes(int gb)
{
	return gb <= 0 ? 0 : static_cast<uint64_t>(gb) * 1024ULL * 1024ULL * 1024ULL;
}

} // namespace playtape::logic
